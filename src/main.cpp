#include <iostream>
#include <array>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <stdexcept>
#include <thread>
#include <future>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <memory>
#include <chrono>
#include <deque>

using namespace std;

#include "Person.h"
#include "Snapshot.h"

struct Parameters {
    int N = 1000;
    int days = 365;
    uint64_t seed = 42;

    double beta = 0.08;
    int infectiousDays = 7;
    double mortality = 0.01;

    int initiallyInfected = 10;
    double vaccinatedFraction = 0.0;

    double maskFactor = 1.0;
    double lockdownFactor = 0.3;
    double thetaOn = 0.02;
    double thetaOff = 0.005;

    int threads = 1;             // Thread-pool worker count
    int chunks = 1;              // Number of tasks/partitions per day
    string mode = "thread";      // thread or pool
    string partition = "strips"; // strips, blocks, interleaved

    int snapshotEvery = 0;
    string snapshotMode = "none"; // none, blocking, async
    int maxPending = 2;
    int ioLatencyMs = 0;

    bool fixedDays = false;
    bool benchmark = false;
    int batchWorkers = 0;
    string outputFile = "results.csv";

    bool sweepMode = false;
    vector<double> sweepBetas{0.04, 0.08, 0.12};
    vector<double> sweepVaccinations{0.0, 0.2};
    vector<uint64_t> sweepSeeds{1, 2, 3};
    int sweepWorkers = 4;
    int sweepTimeLimitSeconds = 0;
    string sweepOutput = "sweep_results.csv";
};

// -------------------- DETERMINISTIC RANDOM --------------------

uint64_t hashValue(uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

uint64_t randomHash(uint64_t seed, uint64_t day,
                    uint64_t cell, uint64_t stream) {
    uint64_t x = hashValue(seed);
    x ^= hashValue(day + 0x123456789ULL);
    x ^= hashValue(cell + 0xabcdef123ULL);
    x ^= hashValue(stream + 0x987654321ULL);
    return hashValue(x);
}

double random01(uint64_t seed, uint64_t day,
                uint64_t cell, uint64_t stream) {
    return static_cast<double>(randomHash(seed, day, cell, stream) >> 11) *
           (1.0 / 9007199254740992.0);
}

// -------------------- DAILY COUNTS --------------------

struct Counts {
    long long S = 0, I = 0, R = 0, V = 0, D = 0;

    Counts& operator+=(const Counts& other) {
        S += other.S; I += other.I; R += other.R;
        V += other.V; D += other.D;
        return *this;
    }
};

// -------------------- THREAD POOL --------------------

class ThreadPool {
private:
    vector<thread> workers;
    queue<function<void()>> tasks;
    mutex queueMutex;
    condition_variable condition;
    bool stop = false;

public:
    explicit ThreadPool(int threadCount) {
        for (int i = 0; i < threadCount; ++i) {
            workers.emplace_back([this]() {
                while (true) {
                    function<void()> task;
                    {
                        unique_lock<mutex> lock(queueMutex);
                        condition.wait(lock, [this]() {
                            return stop || !tasks.empty();
                        });

                        if (stop && tasks.empty()) return;

                        task = move(tasks.front());
                        tasks.pop();
                    }
                    task();
                }
            });
        }
    }

    void enqueue(function<void()> task) {
        {
            lock_guard<mutex> lock(queueMutex);
            if (stop) throw runtime_error("Cannot enqueue on stopped thread pool.");
            tasks.push(move(task));
        }
        condition.notify_one();
    }

    ~ThreadPool() {
        {
            lock_guard<mutex> lock(queueMutex);
            stop = true;
        }
        condition.notify_all();
        for (thread& worker : workers) {
            if (worker.joinable()) worker.join();
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
};

// -------------------- C2 PARAMETER SWEEP SUMMARY --------------------

struct RunSummary {
    int runId = 0;
    double beta = 0.0;
    double vaccinatedFraction = 0.0;
    uint64_t seed = 0;
    double peakInfectedFraction = 0.0;
    int peakDay = 0;
    long long totalInfected = 0;
    long long totalDeaths = 0;
    int daysRun = 0;
};

// -------------------- SIMULATION --------------------

class Simulation {
private:
    int N;
    size_t totalCells;
    Parameters params;
    vector<Person> current;
    vector<Person> next;
    bool lockdownActive = false;

    int snapshotFailures = 0;
    using PendingSnapshot = pair<string, future<void>>;

    void reportSnapshotResult(PendingSnapshot& pending) {
        try {
            pending.second.get();
        } catch (const exception& error) {
            ++snapshotFailures;
            cerr << pending.first << ": " << error.what() << "\n";
            return;
        }
        if (!params.benchmark) cout << "Snapshot saved: " << pending.first << "\n";
    }

    void saveSnapshotBlocking(int day) {
        string filename = snapshotFilename(day);
        writePPM(current, N, filename, params.ioLatencyMs);
        if (!params.benchmark) cout << "Snapshot saved: " << filename << "\n";
    }

    void submitSnapshotAsync(int day, deque<PendingSnapshot>& pending) {
        // Enforce the limit before submitting another task. Waiting on the
        // front of the deque means we wait for the oldest submitted write.
        if (pending.size() >= static_cast<size_t>(params.maxPending)) {
            reportSnapshotResult(pending.front());
            pending.pop_front();
        }

        string filename = snapshotFilename(day);

        // Copy the grid before the simulation can modify/swap it again.
        vector<Person> snapshot = current;

        future<void> result = async(
            launch::async,
            [snapshot = move(snapshot), n = N, filename,
             latency = params.ioLatencyMs]() {
                writePPM(snapshot, n, filename, latency);
            }
        );

        pending.emplace_back(filename, move(result));
        if (!params.benchmark) cout << "Snapshot queued: " << filename
             << " (pending: " << pending.size() << ")\n";
    }

    void finishPendingSnapshots(deque<PendingSnapshot>& pending) {
        while (!pending.empty()) {
            reportSnapshotResult(pending.front());
            pending.pop_front();
        }
    }

    size_t index(int row, int col) const {
        return static_cast<size_t>(row) * static_cast<size_t>(N) +
               static_cast<size_t>(col);
    }

    int countInfectedNeighbours(int row, int col) const {
        // Interior cells have eight valid neighbours. Keep bounds checks at edges.
        if (row > 0 && col > 0 && row < N-1 && col < N-1) {
            const Person* cell = &current[index(row, col)];
            return (cell[-N-1].state == State::Infected)
                 + (cell[-N].state == State::Infected)
                 + (cell[-N+1].state == State::Infected)
                 + (cell[-1].state == State::Infected)
                 + (cell[1].state == State::Infected)
                 + (cell[N-1].state == State::Infected)
                 + (cell[N].state == State::Infected)
                 + (cell[N+1].state == State::Infected);
        }
        int count = 0;
        for (int dr = -1; dr <= 1; ++dr) {
            for (int dc = -1; dc <= 1; ++dc) {
                if (dr == 0 && dc == 0) continue;
                int r = row + dr;
                int c = col + dc;
                if (r >= 0 && r < N && c >= 0 && c < N &&
                    current[index(r, c)].state == State::Infected) {
                    ++count;
                }
            }
        }
        return count;
    }

    double infectionProbability(int k, double betaEff) const {
        return 1.0 - pow(1.0 - betaEff, k);
    }

    void initialize() {
        for (size_t id = 0; id < totalCells; ++id) {
            if (random01(params.seed, 0, id, 2) < params.vaccinatedFraction) {
                current[id].state = State::Vaccinated;
            }
        }

        vector<pair<uint64_t, size_t>> candidates;
        candidates.reserve(totalCells);
        for (size_t id = 0; id < totalCells; ++id) {
            if (current[id].state == State::Susceptible) {
                candidates.push_back({randomHash(params.seed, 0, id, 3), id});
            }
        }

        if (static_cast<size_t>(params.initiallyInfected) > candidates.size()) {
            throw runtime_error("Initially infected count exceeds susceptible population.");
        }

        // Only the lowest I0 (hash, id) pairs matter. The id breaks hash ties.
        if (static_cast<size_t>(params.initiallyInfected) < candidates.size()) {
            nth_element(candidates.begin(), candidates.begin() + params.initiallyInfected,
                        candidates.end());
        }
        for (int i = 0; i < params.initiallyInfected; ++i) {
            size_t id = candidates[static_cast<size_t>(i)].second;
            current[id].state = State::Infected;
            current[id].daysInfected = 0;
        }
        next = current;
    }

    Counts countPopulation(const vector<Person>& grid) const {
        Counts counts;
        for (const Person& person : grid) {
            switch (person.state) {
                case State::Susceptible: ++counts.S; break;
                case State::Infected:    ++counts.I; break;
                case State::Recovered:   ++counts.R; break;
                case State::Vaccinated:  ++counts.V; break;
                case State::Dead:        ++counts.D; break;
            }
        }
        return counts;
    }

    uint64_t cellHash(size_t id, const Person& person) const {
        auto value = static_cast<uint64_t>(person.state) ^
                     (static_cast<uint64_t>(person.daysInfected) << 8);
        return hashValue(hashValue(value) ^ id);
    }

    uint64_t calculateChecksum() const {
        uint64_t checksum = 0;
        for (size_t id = 0; id < current.size(); ++id)
            checksum ^= cellHash(id, current[id]);
        return checksum;
    }

    // Optional serial traversal for long epidemiology runs. Only infectious
    // cells and susceptible neighbours can change on the next day.
    vector<size_t> infected;
    vector<unsigned char> listed;
    uint64_t sparseChecksum = 0;

    void initializeFrontier() {
        listed.resize(totalCells);
        for (size_t id = 0; id < totalCells; ++id)
            if (current[id].state == State::Infected) infected.push_back(id);
        sparseChecksum = calculateChecksum();
    }

    Counts advanceFrontier(int day, double beta, Counts counts) {
        vector<size_t> work = infected;
        for (size_t id : infected) {
            int row = id / N, col = id % N;
            for (int r = max(0, row-1); r <= min(N-1, row+1); ++r) {
                for (int c = max(0, col-1); c <= min(N-1, col+1); ++c) {
                    size_t j = index(r, c);
                    if (!listed[j] && current[j].state == State::Susceptible) {
                        work.push_back(j);
                        listed[j] = 1;
                    }
                }
            }
        }
        infected.clear();
        for (size_t id : work) {
            listed[id] = 0;
            int r = id / N, c = id % N;
            if (current[id].state == State::Infected) --counts.I;
            else --counts.S;
            counts += updateRegion(r, r+1, c, c+1, day, beta);
            if (next[id].state == State::Infected) infected.push_back(id);
            sparseChecksum ^= cellHash(id, current[id]) ^ cellHash(id, next[id]);
        }
        current.swap(next);
        // Restore equality for cells omitted from tomorrow's work list.
        for (size_t id : work) next[id] = current[id];
        return counts;
    }

    void updateLockdown(const Counts& counts) {
        double infectedFraction = static_cast<double>(counts.I) /
                                  static_cast<double>(totalCells);
        if (!lockdownActive && infectedFraction > params.thetaOn) {
            lockdownActive = true;
        } else if (lockdownActive && infectedFraction < params.thetaOff) {
            lockdownActive = false;
        }
    }

    // Each task owns a disjoint rectangle of next[] and its own local counts.
    Counts updateRegion(int rowBegin, int rowEnd,
                        int colBegin, int colEnd,
                        int day, double betaEff) {
        Counts localCounts;

        for (int row = rowBegin; row < rowEnd; ++row) {
            for (int col = colBegin; col < colEnd; ++col) {
                size_t id = index(row, col);
                if (row > 0 && row + 1 < N && col > 0 && col + 64 < N &&
                    col + 64 <= colEnd && col % 64 == 1 && susceptibleStrip(&current[id], N)) {
                    localCounts.S += 64;
                    col += 63;
                    continue;
                }
                const Person& person = current[id];

                if (person.state == State::Susceptible) {
                    int k = countInfectedNeighbours(row, col);
                    double probability = k ? infectionProbability(k, betaEff) : 0.0;
                    double value = random01(params.seed, day, id, 0);

                    next[id] = (value < probability)
                        ? Person{State::Infected, 0} : person;
                } else if (person.state == State::Infected) {
                    int newDuration = person.daysInfected + 1;
                    if (newDuration >= params.infectiousDays) {
                        double deathValue = random01(params.seed, day, id, 1);
                        next[id] = {
                            deathValue < params.mortality ? State::Dead : State::Recovered,
                            0
                        };
                    } else {
                        next[id] = {State::Infected, newDuration};
                    }
                } else {
                    next[id] = person;
                }

                switch (next[id].state) {
                    case State::Susceptible: ++localCounts.S; break;
                    case State::Infected:    ++localCounts.I; break;
                    case State::Recovered:   ++localCounts.R; break;
                    case State::Vaccinated:  ++localCounts.V; break;
                    case State::Dead:        ++localCounts.D; break;
                }
            }
        }
        return localCounts;
    }

    vector<function<Counts()>> makeTasks(int day, double betaEff) {
        vector<function<Counts()>> tasks;
        const int C = params.chunks;
        tasks.reserve(static_cast<size_t>(C));

        if (params.partition == "strips") {
            // C horizontal row strips.
            for (int chunk = 0; chunk < C; ++chunk) {
                int r0 = 1LL * chunk * N / C;
                int r1 = 1LL * (chunk + 1) * N / C;
                tasks.emplace_back([this, r0, r1, day, betaEff]() {
                    return updateRegion(r0, r1, 0, N, day, betaEff);
                });
            }
        } else if (params.partition == "interleaved") {
            // Task i processes rows i, i+C, i+2C, ...
            for (int chunk = 0; chunk < C; ++chunk) {
                tasks.emplace_back([this, chunk, day, betaEff]() {
                    Counts local;
                    for (int row = chunk; row < N; row += params.chunks) {
                        local += updateRegion(row, row + 1, 0, N, day, betaEff);
                    }
                    return local;
                });
            }
        } else { // blocks
            // Arrange C non-overlapping rectangular blocks in a near-square grid.
            int blockRows = static_cast<int>(sqrt(static_cast<double>(C)));
            while (blockRows > 1 && C % blockRows != 0) --blockRows;
            int blockCols = C / blockRows;

            for (int chunk = 0; chunk < C; ++chunk) {
                int blockRow = chunk / blockCols;
                int blockCol = chunk % blockCols;
                int r0 = blockRow * N / blockRows;
                int r1 = min(N, (blockRow + 1) * N / blockRows);
                int c0 = 1LL * blockCol * N / blockCols;
                int c1 = 1LL * (blockCol + 1) * N / blockCols;
                tasks.emplace_back([this, r0, r1, c0, c1, day, betaEff]() {
                    return updateRegion(r0, r1, c0, c1, day, betaEff);
                });
            }
        }
        return tasks;
    }

    Counts combineCounts(const vector<Counts>& partial) const {
        Counts total;
        for (const Counts& item : partial) total += item;
        return total;
    }

public:
    explicit Simulation(const Parameters& p)
        : N(p.N),
          totalCells(static_cast<size_t>(p.N) * static_cast<size_t>(p.N)),
          params(p),
          current(totalCells),
          next(totalCells) {
        initialize();
    }

    // Strategy 1: create C threads every day, one thread per task.
    Counts simulateDayThreadPerDay(int day, double betaEff) {
        vector<function<Counts()>> tasks = makeTasks(day, betaEff);
        vector<thread> workers;
        vector<Counts> partial(tasks.size());

        for (size_t i = 0; i < tasks.size(); ++i) {
            workers.emplace_back([&, i]() {
                partial[i] = tasks[i]();
            });
        }
        for (thread& worker : workers) worker.join();

        current.swap(next);
        return combineCounts(partial);
    }

    // Strategy 2: reuse T pool workers; submit C tasks for each day.
    Counts simulateDayThreadPool(int day, double betaEff, ThreadPool& pool) {
        vector<function<Counts()>> tasks = makeTasks(day, betaEff);
        vector<future<Counts>> futures;
        futures.reserve(tasks.size());

        for (auto& task : tasks) {
            auto promiseObj = make_shared<promise<Counts>>();
            futures.push_back(promiseObj->get_future());
            pool.enqueue([task, promiseObj]() {
                try {
                    promiseObj->set_value(task());
                } catch (...) {
                    promiseObj->set_exception(current_exception());
                }
            });
        }

        vector<Counts> partial;
        partial.reserve(futures.size());
        for (auto& result : futures) partial.push_back(result.get());

        current.swap(next);
        return combineCounts(partial);
    }

    // Run one independent simulation and return its C2 summary.
    // A sweep worker runs one simulation at a time; within that simulation
    // each day is updated sequentially to avoid nested thread oversubscription.
    RunSummary runForSweep(int runId) {
        RunSummary summary;
        summary.runId = runId;
        summary.beta = params.beta;
        summary.vaccinatedFraction = params.vaccinatedFraction;
        summary.seed = params.seed;

        Counts counts = countPopulation(current);
        summary.peakInfectedFraction =
            static_cast<double>(counts.I) / static_cast<double>(totalCells);
        summary.peakDay = 0;
        summary.totalInfected = counts.I;
        summary.totalDeaths = counts.D;
        updateLockdown(counts);

        for (int day = 1; day <= params.days && (counts.I || params.fixedDays); ++day) {
            double betaEff = params.beta * params.maskFactor;
            if (lockdownActive) betaEff *= params.lockdownFactor;

            Counts nextCounts = updateRegion(0, N, 0, N, day, betaEff);
            current.swap(next);
            counts = nextCounts;
            summary.daysRun = day;

            double infectedFraction =
                static_cast<double>(counts.I) / static_cast<double>(totalCells);
            if (infectedFraction > summary.peakInfectedFraction) {
                summary.peakInfectedFraction = infectedFraction;
                summary.peakDay = day;
            }

            // Everyone infected at the end is part of the cumulative total;
            // recovered and dead people were infected previously.
            summary.totalInfected = counts.I + counts.R + counts.D;
            summary.totalDeaths = counts.D;

            updateLockdown(counts);
            if (counts.I == 0 && !params.fixedDays) break;
        }
        return summary;
    }

    void runFixedDays(ThreadPool& pool) {
        updateLockdown(countPopulation(current));
        for (int day = 1; day <= params.days; ++day) {
            double beta = params.beta * params.maskFactor;
            if (lockdownActive) beta *= params.lockdownFactor;
            updateLockdown(simulateDayThreadPool(day, beta, pool));
        }
    }

    void run() {
        ofstream csv;
        if (!params.benchmark) csv.open(params.outputFile);
        if (!params.benchmark && !csv.is_open()) {
            throw runtime_error("Could not open CSV output file.");
        }

        if (!params.benchmark) csv << "day,S,I,R,V,D,beta_eff,checksum\n";

        Counts counts = countPopulation(current);
        double betaEff = params.beta * params.maskFactor;

        if (!params.benchmark) {
            csv << "0," << counts.S << "," << counts.I << ","
                << counts.R << "," << counts.V << "," << counts.D << ","
                << fixed << setprecision(8) << betaEff << ","
                << calculateChecksum() << "\n";

            cout << "Starting "
                 << (params.mode)
                 << " simulation...\n";
            cout << "Grid size: " << N << " x " << N << "\n";
            cout << "Partition: " << params.partition
                 << " | Chunks: " << params.chunks
                 << " | Threads: " << (params.mode == "pool" ? params.threads : (params.mode == "frontier" ? 1 : params.chunks))
                 << "\n";

            if (params.snapshotMode != "none") {
                cout << "Snapshot mode: " << params.snapshotMode
                     << " | Every: " << params.snapshotEvery << " days\n";
                if (params.snapshotMode == "async") {
                    cout << "Maximum pending writes: " << params.maxPending
                         << " | I/O latency: " << params.ioLatencyMs << " ms\n";
                }
            }
        }

        unique_ptr<ThreadPool> pool;
        if (params.mode == "pool") {
            pool = make_unique<ThreadPool>(params.threads);
        }

        if (params.mode == "frontier") initializeFrontier();
        deque<PendingSnapshot> pendingSnapshots;

        updateLockdown(counts);
        const auto start = chrono::steady_clock::now();
        for (int day = 1; day <= params.days && (counts.I || params.fixedDays); ++day) {
            betaEff = params.beta * params.maskFactor;
            if (lockdownActive) betaEff *= params.lockdownFactor;

            if (params.mode == "frontier") {
                counts = advanceFrontier(day, betaEff, counts);
            } else if (params.mode == "pool") {
                counts = simulateDayThreadPool(day, betaEff, *pool);
            } else {
                counts = simulateDayThreadPerDay(day, betaEff);
            }

            if (!params.benchmark) {
                csv << day << "," << counts.S << "," << counts.I << ","
                    << counts.R << "," << counts.V << "," << counts.D << ","
                    << fixed << setprecision(8) << betaEff << ","
                    << (params.mode == "frontier" ? sparseChecksum : calculateChecksum()) << "\n";

                cout << "Day " << day << " | S: " << counts.S
                     << " I: " << counts.I << " R: " << counts.R
                     << " V: " << counts.V << " D: " << counts.D << "\n";
            }

            // Save snapshots after the day's grid update and before the next day.
            if (params.snapshotEvery > 0 &&
                day % params.snapshotEvery == 0) {
                if (params.snapshotMode == "blocking") {
                    saveSnapshotBlocking(day);
                } else if (params.snapshotMode == "async") {
                    submitSnapshotAsync(day, pendingSnapshots);
                }
            }

            updateLockdown(counts);
            if (counts.I == 0 && !params.fixedDays) {
                if (!params.benchmark) cout << "No infected people remain. Simulation ended.\n";
                break;
            }
        }

        // All asynchronous writes must finish before the simulation exits.
        finishPendingSnapshots(pendingSnapshots);
        if (snapshotFailures) throw runtime_error("Snapshot writes failed.");

        if (params.benchmark) {
            chrono::duration<double> elapsed = chrono::steady_clock::now() - start;
            cout << setprecision(12) << elapsed.count() << "\n";
            return;
        }
        csv.close();
        if (!csv) throw runtime_error("Failed to write simulation CSV.");
        cout << "\nSimulation completed.\nCSV saved to: "
             << params.outputFile << "\n";
    }
};

// -------------------- C2 ASYNCHRONOUS PARAMETER SWEEP --------------------

struct SweepRun {
    int runId;
    double beta;
    double vaccination;
    uint64_t seed;
};

struct SweepCompletion {
    RunSummary summary;
    string error;
};

void runParameterSweep(const Parameters& base) {
    vector<SweepRun> runs;
    int nextId = 1;
    for (double beta : base.sweepBetas) {
        for (double vaccination : base.sweepVaccinations) {
            for (uint64_t seed : base.sweepSeeds) {
                runs.push_back({nextId++, beta, vaccination, seed});
            }
        }
    }

    if (runs.empty()) throw runtime_error("Parameter sweep has no runs.");

    ofstream csv(base.sweepOutput);
    if (!csv.is_open()) throw runtime_error("Could not open sweep results CSV.");
    csv << "run_id,beta,vaccinated_fraction,seed,peak_infected_fraction,"
           "peak_day,total_infected,total_deaths,days\n";

    cout << "Starting asynchronous parameter sweep: " << runs.size()
         << " independent runs\n";
    cout << "Sweep workers: " << base.sweepWorkers << "\n";
    if (base.sweepTimeLimitSeconds > 0) {
        cout << "Time limit: " << base.sweepTimeLimitSeconds << " seconds\n";
    } else {
        cout << "Time limit: none\n";
    }

    mutex sharedMutex;
    condition_variable sharedCondition;
    queue<int> waiting;
    queue<SweepCompletion> completed;
    vector<bool> started(runs.size(), false);
    bool stopStarting = false;
    int active = 0;
    auto deadline = chrono::steady_clock::time_point::max();
    if (base.sweepTimeLimitSeconds > 0) {
        deadline = chrono::steady_clock::now() +
                   chrono::seconds(base.sweepTimeLimitSeconds);
    }

    for (size_t i = 0; i < runs.size(); ++i) waiting.push(static_cast<int>(i));

    auto worker = [&]() {
        while (true) {
            int index = -1;
            {
                unique_lock<mutex> lock(sharedMutex);
                sharedCondition.wait(lock, [&]() {
                    return stopStarting || !waiting.empty();
                });
                if (base.sweepTimeLimitSeconds > 0 &&
                    chrono::steady_clock::now() >= deadline) {
                    stopStarting = true;
                }
                if (stopStarting || waiting.empty()) return;
                index = waiting.front();
                waiting.pop();
                started[static_cast<size_t>(index)] = true;
                ++active;
            }

            SweepCompletion result;
            try {
                Parameters runParams = base;
                runParams.sweepMode = false;
                runParams.beta = runs[static_cast<size_t>(index)].beta;
                runParams.vaccinatedFraction = runs[static_cast<size_t>(index)].vaccination;
                runParams.seed = runs[static_cast<size_t>(index)].seed;
                runParams.snapshotMode = "none";
                runParams.snapshotEvery = 0;
                Simulation simulation(runParams);
                result.summary = simulation.runForSweep(runs[static_cast<size_t>(index)].runId);
            } catch (const exception& e) {
                result.error = e.what();
                result.summary.runId = runs[static_cast<size_t>(index)].runId;
                result.summary.beta = runs[static_cast<size_t>(index)].beta;
                result.summary.vaccinatedFraction = runs[static_cast<size_t>(index)].vaccination;
                result.summary.seed = runs[static_cast<size_t>(index)].seed;
            } catch (...) {
                result.error = "unknown error";
            }

            {
                lock_guard<mutex> lock(sharedMutex);
                completed.push(move(result));
                --active;
            }
            sharedCondition.notify_all();
        }
    };

    vector<thread> workers;
    for (int i = 0; i < min(base.sweepWorkers, static_cast<int>(runs.size())); ++i) {
        workers.emplace_back(worker);
    }

    int completedCount = 0;
    int failures = 0;
    bool deadlineReached = false;
    while (completedCount < static_cast<int>(runs.size())) {
        SweepCompletion result;
        bool haveResult = false;
        {
            unique_lock<mutex> lock(sharedMutex);
            if (base.sweepTimeLimitSeconds > 0 && !deadlineReached) {
                sharedCondition.wait_until(lock, deadline, [&]() {
                    return !completed.empty() ||
                           (active == 0 && (stopStarting || waiting.empty()));
                });
                if (chrono::steady_clock::now() >= deadline) {
                    deadlineReached = true;
                    stopStarting = true;
                }
            } else {
                sharedCondition.wait(lock, [&]() {
                    return !completed.empty() ||
                           (active == 0 && (stopStarting || waiting.empty()));
                });
            }

            if (!completed.empty()) {
                result = move(completed.front());
                completed.pop();
                haveResult = true;
            } else if (active == 0 && (stopStarting || waiting.empty())) {
                break;
            }
        }

        if (deadlineReached) sharedCondition.notify_all();

        if (haveResult) {
            ++completedCount;
            if (result.error.empty()) {
                const RunSummary& r = result.summary;
                csv << r.runId << "," << setprecision(8) << r.beta << ","
                    << r.vaccinatedFraction << "," << r.seed << ","
                    << r.peakInfectedFraction << "," << r.peakDay << ","
                    << r.totalInfected << "," << r.totalDeaths << ","
                    << r.daysRun << "\n";
                csv.flush();
                cout << "Run " << r.runId << " completed: " << completedCount
                     << "/" << runs.size() << " runs done\n";
            } else {
                ++failures;
                cerr << "Run " << result.summary.runId << " failed: "
                     << result.error << "\n";
                cout << completedCount << "/" << runs.size() << " runs done\n";
            }
        }
    }

    {
        lock_guard<mutex> lock(sharedMutex);
        stopStarting = true;
    }
    sharedCondition.notify_all();
    for (thread& t : workers) if (t.joinable()) t.join();

    // The consumer exits only after all active workers have published results.
    vector<int> missing;
    for (size_t i = 0; i < runs.size(); ++i) {
        if (!started[i]) missing.push_back(runs[i].runId);
    }

    csv.close();
    if (!csv) throw runtime_error("Failed to write sweep CSV.");
    if (failures) throw runtime_error(to_string(failures) + " sweep run(s) failed.");
    cout << "\nParameter sweep finished. Completed: " << completedCount
         << "/" << runs.size() << "\n";
    cout << "Results CSV: " << base.sweepOutput << "\n";
    if (!missing.empty()) {
        cout << "Runs not started (cancelled after time limit): ";
        for (size_t i = 0; i < missing.size(); ++i) {
            if (i) cout << ", ";
            cout << missing[i];
        }
        cout << "\n";
    } else {
        cout << "Missing runs: none\n";
    }
}

vector<double> parseDoubleList(const string& value) {
    vector<double> values;
    if (value.empty() || value.back() == ',') throw runtime_error("Empty sweep item.");
    stringstream stream(value);
    string item;
    while (getline(stream, item, ',')) {
        if (item.empty()) throw runtime_error("Empty value in sweep list.");
        size_t used = 0;
        double parsed = stod(item, &used);
        if (!isfinite(parsed) || used != item.size()) throw runtime_error("Invalid number in sweep list: " + item);
        values.push_back(parsed);
    }
    if (values.empty()) throw runtime_error("Sweep list cannot be empty.");
    return values;
}

vector<uint64_t> parseSeedList(const string& value) {
    vector<uint64_t> values;
    if (value.empty() || value.back() == ',') throw runtime_error("Empty sweep item.");
    stringstream stream(value);
    string item;
    while (getline(stream, item, ',')) {
        if (item.empty() || item.find('-') != string::npos) throw runtime_error("Invalid seed in sweep list.");
        size_t used = 0;
        unsigned long long parsed = stoull(item, &used);
        if (used != item.size()) throw runtime_error("Invalid seed in sweep list: " + item);
        values.push_back(static_cast<uint64_t>(parsed));
    }
    if (values.empty()) throw runtime_error("Seed list cannot be empty.");
    return values;
}

// -------------------- COMMAND-LINE ARGUMENTS --------------------

void printHelp() {
    cout << R"(
Pandemic Simulation - Parallel simulation and sweeps

Options:
  --N VALUE                 Grid size (default: 1000)
  --days VALUE              Maximum simulation days (default: 365)
  --seed VALUE              Random seed (default: 42)
  --beta VALUE              Transmission probability (default: 0.08)
  --d VALUE                 Infectious days (default: 7)
  --mu VALUE                Mortality probability (default: 0.01)
  --I0 VALUE                Initially infected people (default: 10)
  --v VALUE                 Vaccinated fraction (default: 0)
  --mask VALUE              Mask factor (default: 1)
  --lambda VALUE            Lockdown factor (default: 0.3)
  --theta-on VALUE          Lockdown activation threshold (default: 0.02)
  --theta-off VALUE         Lockdown removal threshold (default: 0.005)

  --mode thread|pool|frontier  Execution mode (default: thread)
  --threads VALUE           Thread-pool worker count T (default: 1)
  --chunks VALUE            Number of tasks/partitions C (default: 1)
  --partition strips|blocks|interleaved
                            Work partition strategy (default: strips)

  --snapshot-every VALUE    Save a PPM snapshot every K days (default: 0)
  --snapshot-mode VALUE     none, blocking, or async (default: none)
  --max-pending VALUE       Maximum pending async writes Q (default: 2)
  --io-latency VALUE        Artificial write delay in milliseconds (default: 0)
  --output VALUE            CSV output filename (default: results.csv)
  --batch-workers R         D4 timing for 32 runs across R pools
  --benchmark               Print loop seconds and suppress daily output
  --fixed-days              Run all requested days, even if I becomes zero

  --sweep                   Run the asynchronous C2 parameter sweep
  --sweep-beta LIST         Comma-separated beta values (default: 0.04,0.08,0.12)
  --sweep-v LIST            Comma-separated vaccination fractions (default: 0,0.2)
  --sweep-seeds LIST        Comma-separated seeds (default: 1,2,3)
  --sweep-workers VALUE     Concurrent independent runs (default: 4)
  --sweep-time-limit VALUE  Time limit in seconds; 0 means unlimited
  --sweep-output VALUE      Sweep results CSV (default: sweep_results.csv)
  --help                    Display this help
)";
}

Parameters parseArguments(int argc, char* argv[]) {
    Parameters p;

    for (int i = 1; i < argc; ++i) {
        string option = argv[i];

        if (option == "--help") {
            printHelp();
            exit(0);
        }
        if (option == "--benchmark") {
            p.benchmark = true;
            continue;
        }
        if (option == "--fixed-days") {
            p.fixedDays = true;
            continue;
        }
        if (option == "--sweep") {
            p.sweepMode = true;
            continue;
        }

        if (i + 1 >= argc) throw runtime_error("Missing value for " + option);
        string value = argv[++i];
        stringstream ss(value);

        if (option == "--N") ss >> p.N;
        else if (option == "--days") ss >> p.days;
        else if (option == "--seed") ss >> p.seed;
        else if (option == "--beta") ss >> p.beta;
        else if (option == "--d") ss >> p.infectiousDays;
        else if (option == "--mu") ss >> p.mortality;
        else if (option == "--I0") ss >> p.initiallyInfected;
        else if (option == "--v") ss >> p.vaccinatedFraction;
        else if (option == "--mask") ss >> p.maskFactor;
        else if (option == "--lambda") ss >> p.lockdownFactor;
        else if (option == "--theta-on") ss >> p.thetaOn;
        else if (option == "--theta-off") ss >> p.thetaOff;
        else if (option == "--batch-workers") ss >> p.batchWorkers;
        else if (option == "--threads") ss >> p.threads;
        else if (option == "--chunks") ss >> p.chunks;
        else if (option == "--mode") p.mode = value;
        else if (option == "--partition") p.partition = value;
        else if (option == "--snapshot-every") ss >> p.snapshotEvery;
        else if (option == "--snapshot-mode") p.snapshotMode = value;
        else if (option == "--max-pending") ss >> p.maxPending;
        else if (option == "--io-latency") ss >> p.ioLatencyMs;
        else if (option == "--output") p.outputFile = value;
        else if (option == "--sweep-beta") p.sweepBetas = parseDoubleList(value);
        else if (option == "--sweep-v") p.sweepVaccinations = parseDoubleList(value);
        else if (option == "--sweep-seeds") p.sweepSeeds = parseSeedList(value);
        else if (option == "--sweep-workers") ss >> p.sweepWorkers;
        else if (option == "--sweep-time-limit") ss >> p.sweepTimeLimitSeconds;
        else if (option == "--sweep-output") p.sweepOutput = value;
        else throw runtime_error("Unknown option: " + option);

        if ((!ss || !ss.eof() ||
             (option == "--seed" && value.find('-') != string::npos)) && option != "--mode" && option != "--partition" &&
            option != "--snapshot-mode" && option != "--output" &&
            option != "--sweep-beta" && option != "--sweep-v" &&
            option != "--sweep-seeds" && option != "--sweep-output") {
            throw runtime_error("Invalid value for " + option);
        }
    }

    if (p.batchWorkers < 0 || p.batchWorkers > 32 || p.N <= 0 || p.N > 46340 || p.days < 0 ||
        p.infectiousDays <= 0 || p.initiallyInfected < 0 ||
        p.threads <= 0 || p.chunks <= 0 || p.snapshotEvery < 0 ||
        p.maxPending <= 0 || p.ioLatencyMs < 0 ||
        p.sweepWorkers <= 0 || p.sweepTimeLimitSeconds < 0) {
        throw runtime_error("Integer parameters are outside valid ranges.");
    }

    if (p.beta < 0.0 || p.beta > 1.0 ||
        p.mortality < 0.0 || p.mortality > 1.0 ||
        p.vaccinatedFraction < 0.0 || p.vaccinatedFraction > 1.0 ||
        p.maskFactor <= 0.0 || p.maskFactor > 1.0 ||
        p.lockdownFactor < 0.0 || p.lockdownFactor > 1.0 ||
        p.thetaOn < 0.0 || p.thetaOn > 1.0 ||
        p.thetaOff < 0.0 || p.thetaOff > 1.0 ||
        p.thetaOff > p.thetaOn) {
        throw runtime_error("One or more probability parameters are invalid.");
    }

    if (p.mode != "thread" && p.mode != "pool" && p.mode != "frontier") {
        throw runtime_error("--mode must be thread, pool or frontier.");
    }
    if (p.partition != "strips" && p.partition != "blocks" &&
        p.partition != "interleaved") {
        throw runtime_error("--partition must be strips, blocks, or interleaved.");
    }
    if (p.snapshotMode != "none" && p.snapshotMode != "blocking" &&
        p.snapshotMode != "async") {
        throw runtime_error("Snapshot mode must be none, blocking, or async.");
    }
    if (p.snapshotMode != "none" && p.snapshotEvery == 0) {
        throw runtime_error("Set --snapshot-every to a positive K when snapshots are enabled.");
    }
    for (double value : p.sweepBetas) {
        if (value < 0.0 || value > 1.0) throw runtime_error("Sweep beta values must be between 0 and 1.");
    }
    for (double value : p.sweepVaccinations) {
        if (value < 0.0 || value > 1.0) throw runtime_error("Sweep vaccination values must be between 0 and 1.");
    }

    return p;
}

// -------------------- MAIN --------------------

// Prepare all grids and pools before timing. Each lane owns its pool and
// a disjoint set of seeds, so there is no shared progress counter.
void timeBatch(Parameters p) {
    vector<unique_ptr<Simulation>> runs;
    vector<unique_ptr<ThreadPool>> pools;
    for (int i = 0; i < 32; ++i) {
        p.seed = i + 1;
        runs.push_back(make_unique<Simulation>(p));
    }
    for (int lane = 0; lane < p.batchWorkers; ++lane)
        pools.push_back(make_unique<ThreadPool>(p.threads));

    vector<future<void>> jobs;
    const auto start = chrono::steady_clock::now();
    for (int lane = 0; lane < p.batchWorkers; ++lane) {
        jobs.push_back(async(launch::async, [&, lane] {
            for (int i = lane; i < 32; i += p.batchWorkers)
                runs[i]->runFixedDays(*pools[lane]);
        }));
    }
    for (auto& job : jobs) job.get();
    chrono::duration<double> elapsed = chrono::steady_clock::now() - start;
    cout << setprecision(12) << elapsed.count() << "\n";
}

int main(int argc, char* argv[]) {
    try {
        Parameters params = parseArguments(argc, argv);
        if (params.batchWorkers) {
            timeBatch(params);
        } else if (params.sweepMode) {
            runParameterSweep(params);
        } else {
            Simulation simulation(params);
            simulation.run();
        }
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}

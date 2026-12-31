#include <chrono>

#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <numeric>
#include <stdexcept>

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

    int threads = 1;
    int chunks = 1;

    int snapshotEvery = 0;
    int ioLatencyMs = 0;
    string snapshotMode = "none";

    bool fixedDays = false;
    bool benchmark = false;
    string outputFile = "results.csv";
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
    uint64_t value = randomHash(seed, day, cell, stream);
    return static_cast<double>(value >> 11) *
           (1.0 / 9007199254740992.0);
}

// -------------------- DAILY COUNTS --------------------

struct Counts {
    long long S = 0;
    long long I = 0;
    long long R = 0;
    long long V = 0;
    long long D = 0;
};

// -------------------- SIMULATION --------------------

class Simulation {
private:
    int N;
    Parameters params;

    vector<Person> current;
    vector<Person> next;

    bool lockdownActive = false;

    int index(int row, int col) const {
        return row * N + col;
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

        for (int dr = -1; dr <= 1; dr++) {
            for (int dc = -1; dc <= 1; dc++) {
                if (dr == 0 && dc == 0) {
                    continue;
                }

                int r = row + dr;
                int c = col + dc;

                if (r >= 0 && r < N && c >= 0 && c < N) {
                    if (current[index(r, c)].state == State::Infected) {
                        count++;
                    }
                }
            }
        }

        return count;
    }

    double infectionProbability(int k, double betaEff) const {
        return 1.0 - pow(1.0 - betaEff, k);
    }

    void initialize() {
        int totalCells = N * N;

        // First, vaccinate a random fraction of the population.
        for (int id = 0; id < totalCells; id++) {
            double value = random01(params.seed, 0, id, 2);

            if (value < params.vaccinatedFraction) {
                current[id].state = State::Vaccinated;
            }
        }

        // Then select initially infected people from susceptible cells.
        vector<pair<uint64_t, int>> candidates;

        for (int id = 0; id < totalCells; id++) {
            if (current[id].state == State::Susceptible) {
                candidates.push_back({
                    randomHash(params.seed, 0, id, 3), id
                });
            }
        }

        if (params.initiallyInfected > static_cast<int>(candidates.size())) {
            throw runtime_error(
                "Initially infected count exceeds susceptible population."
            );
        }

        // Only the lowest I0 (hash, id) pairs matter. The id breaks hash ties.
        if (static_cast<size_t>(params.initiallyInfected) < candidates.size()) {
            nth_element(candidates.begin(), candidates.begin() + params.initiallyInfected,
                        candidates.end());
        }

        for (int i = 0; i < params.initiallyInfected; i++) {
            int id = candidates[i].second;
            current[id].state = State::Infected;
            current[id].daysInfected = 0;
        }

        next = current;
    }

    Counts countPopulation(const vector<Person>& grid) const {
        Counts counts;

        for (const Person& person : grid) {
            switch (person.state) {
                case State::Susceptible:
                    counts.S++;
                    break;

                case State::Infected:
                    counts.I++;
                    break;

                case State::Recovered:
                    counts.R++;
                    break;

                case State::Vaccinated:
                    counts.V++;
                    break;

                case State::Dead:
                    counts.D++;
                    break;
            }
        }

        return counts;
    }

    uint64_t calculateChecksum() const {
        uint64_t checksum = 0;

        for (size_t id = 0; id < current.size(); id++) {
            uint64_t value =
                static_cast<uint64_t>(current[id].state);

            value = hashValue(
                value ^ (static_cast<uint64_t>(
                    current[id].daysInfected) << 8)
            );

            checksum ^= hashValue(value ^ id);
        }

        return checksum;
    }

    void updateLockdown(const Counts& counts) {
        double infectedFraction =
            static_cast<double>(counts.I) /
            static_cast<double>(N * N);

        if (!lockdownActive && infectedFraction > params.thetaOn) {
            lockdownActive = true;
        }
        else if (lockdownActive &&
                 infectedFraction < params.thetaOff) {
            lockdownActive = false;
        }
    }

public:
    Simulation(const Parameters& p)
        : N(p.N),
          params(p),
          current(N * N),
          next(N * N) {

        initialize();
    }

    Counts simulateDay(int day, double betaEff) {
        for (int row = 0; row < N; row++) {
            for (int col = 0; col < N; col++) {
                int id = index(row, col);

                if (row > 0 && row + 1 < N && col > 0 && col + 64 < N &&
                    col + 64 <= N && col % 64 == 1 && susceptibleStrip(&current[id], N)) {
                    col += 63;
                    continue;
                }
                const Person& person = current[id];

                // Susceptible person
                if (person.state == State::Susceptible) {
                    int k = countInfectedNeighbours(row, col);

                    double probability = k ? infectionProbability(k, betaEff) : 0.0;

                    double randomValue =
                        random01(params.seed, day, id, 0);

                    if (randomValue < probability) {
                        next[id].state = State::Infected;
                        next[id].daysInfected = 0;
                    }
                    else {
                        next[id] = person;
                    }
                }

                // Infected person
                else if (person.state == State::Infected) {
                    int newDuration = person.daysInfected + 1;

                    if (newDuration >= params.infectiousDays) {
                        double deathValue =
                            random01(params.seed, day, id, 1);

                        if (deathValue < params.mortality) {
                            next[id].state = State::Dead;
                        }
                        else {
                            next[id].state = State::Recovered;
                        }

                        next[id].daysInfected = 0;
                    }
                    else {
                        next[id].state = State::Infected;
                        next[id].daysInfected = newDuration;
                    }
                }

                // Recovered, vaccinated and dead people
                else {
                    next[id] = person;
                }
            }
        }

        // All cells have been updated. Swap the grids.
        current.swap(next);

        return countPopulation(current);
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
            csv << "0,"
                << counts.S << ","
                << counts.I << ","
                << counts.R << ","
                << counts.V << ","
                << counts.D << ","
                << fixed << setprecision(8) << betaEff << ","
                << calculateChecksum() << "\n";

            cout << "Starting sequential simulation...\n";
            cout << "Grid size: " << N << " x " << N << "\n";
        }

        updateLockdown(counts);
        const auto start = chrono::steady_clock::now();
        for (int day = 1; day <= params.days && (counts.I || params.fixedDays); day++) {

            // Apply the lockdown decision made from the previous day's totals.
            betaEff = params.beta * params.maskFactor;

            if (lockdownActive) {
                betaEff *= params.lockdownFactor;
            }

            counts = simulateDay(day, betaEff);

            if (!params.benchmark) {
                csv << day << ","
                    << counts.S << ","
                    << counts.I << ","
                    << counts.R << ","
                    << counts.V << ","
                    << counts.D << ","
                    << fixed << setprecision(8) << betaEff << ","
                    << calculateChecksum() << "\n";

                cout << "Day " << day
                     << " | S: " << counts.S
                     << " I: " << counts.I
                     << " R: " << counts.R
                     << " V: " << counts.V
                     << " D: " << counts.D << "\n";
            }

            if (params.snapshotMode == "blocking" && day % params.snapshotEvery == 0)
                writePPM(current, N, snapshotFilename(day), params.ioLatencyMs);

            // Today's totals determine tomorrow's lockdown status.
            updateLockdown(counts);

            if (counts.I == 0 && !params.fixedDays) {
                if (!params.benchmark) cout << "No infected people remain. Simulation ended.\n";
                break;
            }
        }

        if (params.benchmark) {
            chrono::duration<double> elapsed = chrono::steady_clock::now() - start;
            cout << setprecision(12) << elapsed.count() << "\n";
            return;
        }
        csv.close();
        if (!csv) throw runtime_error("Failed to write simulation CSV.");

        cout << "\nSimulation completed.\n";
        cout << "CSV saved to: " << params.outputFile << "\n";
    }
};

// -------------------- COMMAND-LINE ARGUMENTS --------------------

void printHelp() {
    cout << R"(
Pandemic Simulation - Part A

Options:
  --N VALUE                 Grid size (default: 1000)
  --days VALUE             Maximum simulation days (default: 365)
  --seed VALUE             Random seed (default: 42)

  --beta VALUE             Transmission probability (default: 0.08)
  --d VALUE                Infectious days (default: 7)
  --mu VALUE               Mortality probability (default: 0.01)
  --I0 VALUE               Initially infected people (default: 10)
  --v VALUE                Vaccinated fraction (default: 0)

  --mask VALUE             Mask factor (default: 1)
  --lambda VALUE           Lockdown factor (default: 0.3)
  --theta-on VALUE         Lockdown activation threshold (default: 0.02)
  --theta-off VALUE        Lockdown removal threshold (default: 0.005)

  --threads VALUE          Thread count setting (Part B; default: 1)
  --chunks VALUE           Chunk count setting (Part B; default: 1)

  --io-latency VALUE       Artificial delay per snapshot in milliseconds
  --snapshot-every VALUE   Snapshot interval setting (Part C; default: 0)
  --snapshot-mode VALUE    none or blocking (Part C; default: none)

  --output VALUE           CSV output filename (default: results.csv)
  --benchmark               Print loop seconds and suppress daily output
  --fixed-days             Run all requested days, even if I becomes zero
  --help                   Display this help
)";
}

Parameters parseArguments(int argc, char* argv[]) {
    Parameters p;

    for (int i = 1; i < argc; i++) {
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

        if (i + 1 >= argc) {
            throw runtime_error("Missing value for " + option);
        }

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

        else if (option == "--threads") ss >> p.threads;
        else if (option == "--chunks") ss >> p.chunks;

        else if (option == "--io-latency") ss >> p.ioLatencyMs;
        else if (option == "--snapshot-every") ss >> p.snapshotEvery;
        else if (option == "--snapshot-mode") p.snapshotMode = value;

        else if (option == "--output") p.outputFile = value;

        else {
            throw runtime_error("Unknown option: " + option);
        }

        if ((!ss || !ss.eof() ||
             (option == "--seed" && value.find('-') != string::npos)) && option != "--snapshot-mode" && option != "--output") {
            throw runtime_error("Invalid value for " + option);
        }
    }

    // Validate parameters.
    if (p.N <= 0 || p.N > 46340 || p.days < 0 || p.infectiousDays <= 0 ||
        p.initiallyInfected < 0 || p.threads <= 0 ||
        p.chunks <= 0 || p.snapshotEvery < 0) {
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

    if (p.ioLatencyMs < 0 || (p.snapshotMode == "blocking" && p.snapshotEvery == 0))
        throw runtime_error("Snapshot interval must be positive and latency nonnegative.");
    if (p.snapshotMode != "none" && p.snapshotMode != "blocking") {
        throw runtime_error("Snapshot mode must be none or blocking.");
    }

    return p;
}

// -------------------- MAIN --------------------

int main(int argc, char* argv[]) {
    try {
        Parameters params = parseArguments(argc, argv);

        Simulation simulation(params);
        simulation.run();
    }
    catch (const exception& e) {
        cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}

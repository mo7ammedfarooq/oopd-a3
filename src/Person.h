#ifndef PERSON_H
#define PERSON_H

enum class State {
    Susceptible,
    Infected,
    Recovered,
    Vaccinated,
    Dead
};

struct Person {
    State state = State::Susceptible;
    int daysInfected = 0;
};

// The 64 cells and their one-cell halo are all susceptible. A susceptible
// cell has never changed, so its entry in the other buffer is already correct.
inline bool susceptibleStrip(const Person* first, int stride) {
    unsigned states = 0;
    for (int i = -1; i <= 64; ++i) {
        states |= static_cast<unsigned>(first[i - stride].state);
        states |= static_cast<unsigned>(first[i].state);
        states |= static_cast<unsigned>(first[i + stride].state);
    }
    return states == 0;
}

#endif
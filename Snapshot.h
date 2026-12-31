#pragma once

#include "Person.h"
#include <array>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

// -------------------- PPM SNAPSHOT WRITER --------------------

// Each state has one fixed RGB colour.
inline std::array<unsigned char, 3> stateColour(State state) {
    switch (state) {
        case State::Susceptible: return {220, 220, 220}; // light grey
        case State::Infected:    return {230,  40,  40}; // red
        case State::Recovered:   return { 40, 170,  70}; // green
        case State::Vaccinated:  return { 40, 100, 220}; // blue
        case State::Dead:        return { 20,  20,  20}; // black
    }
    return {0, 0, 0};
}

// Writes a binary PPM (P6) image. The grid passed here must not be
// modified while this function is reading it.
inline void writePPM(const std::vector<Person>& grid, int N,
              const std::string& filename, int ioLatencyMs) {
    if (ioLatencyMs > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(ioLatencyMs));
    }

    std::ofstream image(filename, std::ios::binary);
    if (!image.is_open()) {
        throw std::runtime_error("Could not open snapshot file: " + filename);
    }

    image << "P6\n" << N << " " << N << "\n255\n";

    for (const Person& person : grid) {
        auto rgb = stateColour(person.state);
        image.write(reinterpret_cast<const char*>(rgb.data()), 3);
    }

    image.close();
    if (!image.good()) {
        throw std::runtime_error("Failed while writing snapshot file: " + filename);
    }
}

inline std::string snapshotFilename(int day) {
    std::ostringstream name;
    name << "snapshot_day_" << std::setw(4) << std::setfill('0') << day << ".ppm";
    return name.str();
}

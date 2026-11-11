#ifndef SIMULATION_H
#define SIMULATION_H

#include <vector>
#include "Person.h"
#include <cmath>
class Simulation
{
private:
    int N;
    std::vector<std::vector<Person>> current;
    std::vector<std::vector<Person>> next;

public:
    Simulation(int size)
        : N(size),
          current(size, std::vector<Person>(size)),
          next(size, std::vector<Person>(size))
    {
    }

    int countInfectedNeighbours(int row, int col) const
    {
        int count = 0;

        for (int dr = -1; dr <= 1; dr++)
        {
            for (int dc = -1; dc <= 1; dc++)
            {
                if (dr == 0 && dc == 0)
                {
                    continue;
                }

                int r = row + dr;
                int c = col + dc;

                if (r >= 0 && r < N && c >= 0 && c < N)
                {
                    if (current[r][c].state == State::Infected)
                    {
                        count++;
                    }
                }
            }
        }

        return count;
    }

    void infectPerson(int row, int col)
    {
        current[row][col].state = State::Infected;
        current[row][col].daysInfected = 0;

        next[row][col] = current[row][col];
    }
    void copyCurrentToNext()
    {
        next = current;
    }
    void swapGrids()
    {
        current.swap(next);
    }
    State getState(int row, int col) const
    {
        return current[row][col].state;
    }

    State getNextState(int row, int col) const
    {
        return next[row][col].state;
    }

    double calculateInfectionProbability(int k, double betaEff) const
    {
        return 1.0 - std::pow(1.0 - betaEff, k);
    }
    bool shouldBecomeInfected(int k, double betaEff, double randomValue) const
    {
        double probability = calculateInfectionProbability(k, betaEff);
        return randomValue < probability;
    }
    void updateSusceptible(int row, int col,

                           double betaEff, double randomValue)
    {

        int k = countInfectedNeighbours(row, col);

        if (shouldBecomeInfected(k, betaEff, randomValue))
        {
            next[row][col].state = State::Infected;
            next[row][col].daysInfected = 0;
        }
        else
        {
            next[row][col] = current[row][col];
        }
    }
    void updateInfected(int row, int col) {
    next[row][col] = current[row][col];

    next[row][col].daysInfected++;
}
};

#endif
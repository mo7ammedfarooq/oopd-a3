#!/bin/bash

set -e

echo "Starting D1 Strong Scaling Benchmark"

THREADS=(1 2 4 8 16)
REPEATS=3

echo "threads,repeat,seconds" > d1_results.csv

for T in "${THREADS[@]}"; do
    for R in $(seq 1 $REPEATS); do
        echo "Running T=$T, repeat=$R"

        /usr/bin/time -p \
        ./pandemic \
            --N 4000 \
            --days 200 \
            --seed 42 \
            --I0 10 \
            --mode pool \
            --threads "$T" \
            --chunks "$((T * 16))" \
            --partition strips \
            --snapshot-mode none \
            --fixed-days \
            --output "d1_T${T}_R${R}.csv" \
            2> timing.txt

        ELAPSED=$(awk '/^real / {print $2}' timing.txt)

        echo "$T,$R,$ELAPSED" >> d1_results.csv
        echo "Elapsed: $ELAPSED seconds"
    done
done

echo "D1 benchmark completed."
echo "Results saved in d1_results.csv"

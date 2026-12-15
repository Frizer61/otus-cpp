#!/usr/bin/env bash
set -euo pipefail

ROOT=$(cd -- "$(dirname -- "$0")" && pwd)
BINARY_HOME=${BINARY_HOME:-"$ROOT/bin"}
INPUT=${1:-"$ROOT/input/AB_NYC_2019.csv"}

printf 'Mean: '
"$BINARY_HOME/mapper_mean" < "$INPUT" | LC_ALL=C sort -k1,1 | "$BINARY_HOME/reducer_mean"
printf 'Variance: '
"$BINARY_HOME/mapper_variance" < "$INPUT" | LC_ALL=C sort -k1,1 | "$BINARY_HOME/reducer_variance"

# OM(m) Byzantine Agreement Simulator

This project is a deterministic C++17 simulator of the oral messages algorithm OM(m) from Lamport, Shostak and Pease (1982).
It runs one commander and n - 1 lieutenants and lets chosen processes act as traitors.
Every message goes into a JSON Lines trace.
Each run checks the interactive consistency conditions IC1 and IC2.

## Toolchain

- The compiler is Apple clang 21.0.0, as reported by `c++ --version`.
- The build tool is GNU Make 3.81.
- The code was built and tested on macOS 27.0.1 on arm64.
- The code uses standard C++17 only and needs no third-party libraries.

## Build

Run these two commands from a clean extraction.

```
make clean
make
```

The build produces three programs.

- `build/om` is the simulator.
- `build/tests` is the test suite.
- `build/experiments` runs the Phase 3 experiments.

## Test

Run the full test suite with one command.

```
make test
```

- It runs the 56 unit checks in `build/tests`, which print `ALL TESTS PASSED` when they all pass.
- It runs `build/experiments`, which prints `Experiments finished with 0 failed checks` when every experiment check passes.
- It runs one valid command that must succeed.
- It runs one invalid command with `n=1` that must exit with a nonzero status.

`make test` stops with an error if any of these steps fail.

## Run

This command runs prediction P3, where traitor 3 omits its messages.

```
./build/om n=4 m=1 order=attack traitors=3:omit out=build/p3.jsonl
```

The program prints this summary and writes the trace to `build/p3.jsonl`.

```
OM(1) with n=4, commander 0 orders ATTACK
Traitors: 3:omit
Default RETREAT, tie RETREAT
Theorem applies (n >= 3m+1, at most m traitors): true
  L1 decides ATTACK; votes 0:ATTACK 2:ATTACK 3:RETREAT
  L2 decides ATTACK; votes 0:ATTACK 1:ATTACK 3:RETREAT
Messages: attempted 9, delivered 7, omitted 2
Recurrence: L(4,1) = 9, matches: true
IC1: pass   IC2: pass
Trace: build/p3.jsonl
```

Run `./build/om help` to print the list of settings.

Each line of the trace is one JSON record of type `run`, `send`, `decision` or `totals`.
A `send` record with `"substituted_default":true` marks an omitted message, and the receiver used the default value in its place.

## Experiments

Run every Phase 3 experiment with one command from the project root.

```
make experiments
```

It runs four groups of scenarios and checks each run.

- The six predictions P1 to P6 from Table 2 of the report.
- The matrix of 1,122 runs over (n, m) pairs (4,1), (7,2), (3,1), (4,2), (5,2) and (6,2), with every traitor set of size 0 to m, every behavior and both orders.
- Fault-free cost runs for n of 4, 7, 10 and 13 with m from 0 to 4.
- The Phase 4 runs C1 to C3. C1 and C2 break IC1, and C3 succeeds below the threshold.

It writes these files.

- `results/traces/P1.jsonl` to `P6.jsonl` and `C1.jsonl` to `C3.jsonl` hold the traces.
- `results/runs.csv` holds one row per matrix run.
- `analysis-report/tables/predictions.tex`, `matrix.tex`, `cost.tex` and `counterexamples.tex` hold the report tables.

Each counterexample can also be rerun on its own.

```
./build/om n=3 m=0 order=attack traitors=0:equivocate allow-extra-faults=yes out=build/c1.jsonl
./build/om n=4 m=2 order=attack traitors=1:equivocate out=build/c2.jsonl
./build/om n=4 m=2 order=retreat traitors=1:equivocate out=build/c3.jsonl
```

The program exits with a nonzero status when any check fails.

## TLA+ model

The `tla` folder holds a TLA+ specification of OM(m) that follows `src/simulator.cpp`.
A traitor in the model can send ATTACK, RETREAT or nothing to each receiver, which covers more cases than the three behaviors of the simulator.
The TLC model checker tests IC1, IC2 and the message count L(n, m).

- `OralMessages.tla` is the specification.
- `RandomOralMessages.tla` samples random traitor messages for sizes that are too large to check in full.
- `n4m1.cfg` and `n5m1.cfg` check every case, and all properties hold.
- `n3m1.cfg`, `n4m2.cfg`, `n6m2_random.cfg` and `n3m0_extra_fault.cfg` fall outside the theorem, and TLC reports a violation of IC1 or IC2.
- `n7m2_random.cfg` samples random runs. No violation was found in 24,000 runs.

These results cover only the listed sizes and do not prove the theorem for every n and m.

TLC needs Java and `tla2tools.jar`, which comes with the TLA+ Toolbox.
The simulator and `make test` do not need either one.
Run these commands from the project root.

```
cd tla
JAR="/Applications/TLA+ Toolbox.app/Contents/Eclipse/tla2tools.jar"
java -cp "$JAR" tlc2.TLC -metadir ../build/tlc -config n4m1.cfg OralMessages.tla
java -cp "$JAR" tlc2.TLC -metadir ../build/tlc -simulate num=2000 -config n7m2_random.cfg RandomOralMessages.tla
```

The `num` option sets the number of random runs for each TLC worker.

## Settings

Every setting is one `key=value` word, and the words can come in any order.

- `n` is the number of processes, which must be at least 2. It is required.
- `m` is the recursion depth and fault bound, which must be at most n - 2. It is required.
- `order` is the commander's order, either `attack` or `retreat`. It is required.
- `commander` is the commander's process id from 0 to n - 1. It defaults to `0`.
- `traitors` lists each traitor as `ID:BEHAVIOR`, for example `0:equivocate,3:corrupt`. It defaults to no traitors.
- `default` is the value a receiver uses for an omitted message. It defaults to `retreat`.
- `tie` is the value a majority vote returns on a tie. It defaults to `retreat`.
- `out` is the path of the trace file. It defaults to `trace.jsonl`.
- `allow-extra-faults=yes` allows more than m traitors for an exploratory run. It defaults to `no`.

A run whose message count L(n, m) exceeds 10,000,000 sends is rejected with exit status 2.

A traitor uses one of three behaviors.

- A `corrupt` traitor sends the opposite of the value it should send.
- An `equivocate` traitor sends ATTACK to even ids and RETREAT to odd ids.
- An `omit` traitor sends nothing, and the receiver uses the default value.

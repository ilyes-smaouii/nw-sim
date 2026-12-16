# network-simulator
Multi-layer multi-purpose network simulating modules

## Status
Early prototype (v0.1, in `src/v0.1/`), see `doc/specs.md` and `doc/roadmap.md`.
v0.1 runs one end-to-end scenario with two simple custom protocols : an
IP-like network protocol with static routing tables, and a MAC-like datalink
protocol that splits messages into size-limited frames. An event queue and
engine drive the simulation, and a Handler plays the part of the physical
environment carrying frames between linked nodes.
Real-world protocols (IP, TCP, UDP, etc.) are not implemented : the older
layer-based code in `src/L2_datalink`, `src/L3_network`, `src/L4_transport` and
`src/common` is an earlier draft, kept for reference and left out of the
default build.

## Build
Requires CMake (3.16+) and a C++20 compiler (tested with GCC 13 and Clang 18).
```sh
git clone https://github.com/ilyes-smaouii/nw-sim.git
cd nw-sim
cmake -S . -B build
cmake --build build
```
Then run the v0.1 demo (A sends a message to C through B, and every hop gets
printed) :
```sh
./build/bin/v0.1-demo
```
To also build the older layer-based code (doesn't fully compile yet), fetch the
`lib/cpp-common` submodule and turn the option on :
```sh
git submodule update --init
cmake -S . -B build -DNW_SIM_BUILD_LEGACY=ON
```

## Intro/context
I just got the idea of trying to create a program that could help simulate networks on all levels
(physical, link, etc.), and created this repo in anticipation.\
If done right, I should be able to simulate for anything, and all protocols, with the
ability to control all parameters.
It's mostly just an idea for now though, I don't know if I'll actually pursue it. If I do and the
standard protocols are too complex to implement - or if the specifications are not accessible
enough -, maybe I could try to create my own protocols.

## Purpose
Mostly for fun/curiosity/coding practice

## File tree
- `src/` : source code written for this project, for now all in C++
- `lib/` : right now only contains a reference to another repo for additional functionality/helper code
- `tests/` : source code related to testing, specifically (I'm considering moving it to `src/`, though)
- A `doc/` for non-code documents that can be read to help other people or myself approach the whole project. In that folder :
  - `journal.md` : a simple journal to keep a log of activity
  - `directions.md` : serves as directions for the project (ideas to explore, notes for future reference, maybe also a roadmap of sorts ?)
  - `roadmap.md` : roadmap with short term, medium term and long term goals/stages to be reached
  - `specs.md` : specifications for classes/other things in code
- `README.md` : file containing an introduction to the project with some context, explanation of the purpose, etc.
- `.clangd` and `.clang-format` : mostly for code formatting and linting
- `CMakeLists.txt` : CMake file for building
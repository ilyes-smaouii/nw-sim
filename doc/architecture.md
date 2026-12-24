# Architecture overview (v0.1)

Short, reader-oriented overview of how nw-sim v0.1 is meant to fit together. For the implementation status see the Status section of `README.md`. For the detailed class notes see `specs.md` and `v0.1_notes.md`. Real-world protocols (IP, TCP, UDP) are not implemented : v0.1 uses two simple custom protocols modelled loosely on a MAC-like datalink layer and an IP-like network layer.

## Concepts
- **Protocol Entities** : one per protocol (or other simulated element). They hold the protocol logic and any state it needs.
- **Handler** : the conceptual environment that contains the entities and coordinates them. It is not a model of the physical world. Physical effects (a cable, WiFi, interference) can be modelled by an entity of their own.
- **Simulation Engine** : runs the simulation by executing Events in order, using a scheduler.
- **Events** : the unit of execution.
- **Messages** : the data entities exchange.

How these are implemented (data structures, ownership, APIs) is documented in `specs.md`, `v0.1_notes.md` and the code, and may change.

## Layers
- **Datalink (MAC-like)** : moves frames between neighbours. Messages larger than a frame are split and reassembled.
- **Network (IP-like)** : picks the next-hop neighbour from a routing table. Each hop is carried by the datalink layer.

## Typical program
1. Start the Simulation Engine.
2. Initialize the Handler (the environment).
3. Add and initialize Protocol Entities.
4. Trigger Events. The Engine executes them, and the entities exchange Messages.

## Directions
Ideas and open questions are in `directions.md`, the plan is in `roadmap.md` and the dated log is in `journal.md`.

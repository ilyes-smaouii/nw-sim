# Architecture overview (v0.1)

Short, reader-oriented overview of how nw-sim v0.1 is meant to fit together. For the implementation status see the Status section of `README.md`. For the detailed class notes see `specs.md` and `v0.1_notes.md`. Real-world protocols (IP, TCP, UDP) are not implemented : v0.1 uses two simple custom protocols modelled loosely on a MAC-like datalink layer and an IP-like network layer.

## Components
- **Protocol Entities** : one class per protocol. They hold the protocol logic and any state it needs.
- **Handler** : owns the entities and dispatches Events to them. It also plays the part of the physical environment (a cable, a WiFi cell) that carries datalink frames between neighbouring nodes.
- **Simulation Engine** : an event queue plus a scheduler. It pops Events and hands them to the Handler.
- **Events** : the unit of execution. An Event is a receiver plus a Message.
- **Messages** : the data passed between entities (shared pointers, see `src/v0.1/messages.hpp`).

## Layers
- **Datalink (MAC-like)** : moves frames between neighbours. Messages larger than a frame are split and reassembled.
- **Network (IP-like)** : picks the next-hop neighbour from a routing table. Each hop is carried by the datalink layer.

## Typical program
1. Start the Simulation Engine.
2. Initialize the Handler (the environment).
3. Add and initialize Protocol Entities, and link them.
4. Trigger Events. The Engine runs them, and the entities exchange Messages through the Handler.

## Directions
Ideas and open questions are in `directions.md`, the plan is in `roadmap.md` and the dated log is in `journal.md`.

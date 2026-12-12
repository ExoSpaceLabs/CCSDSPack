# CCSDSPack architecture

[Documentation index](README.md) | [Main README](../README.md) | [Packet processing flow](FLOW.md)

CCSDSPack separates wire-format processing in a standalone C11 core from the optional C++17 ownership and convenience layer. The following diagrams describe component responsibilities and dependencies. See the [roadmap](V2_2_ROADMAP.md) for development qualification.

## Component architecture

```mermaid
flowchart TB
    subgraph Consumers["Consumers"]
        CAPP["C applications"]
        CPPAPP["C++ applications"]
        HOST["Hosted CLI and configuration"]
    end

    subgraph CPP["C++17 ownership / convenience layer (optional)"]
        direction LR
        PACKET["Packet + secondary-header objects"]
        MANAGER["Manager"]
        VCPP["Validator + raw-buffer adapters"]
    end

    subgraph CORE["C11 protocol core (ccsdspack::c)"]
        direction TB
        subgraph WIRE["Wire and packet primitives"]
            PH["Primary header + packet views / encoding"]
            PEC["CRC16 + byte-order helpers"]
        end
        subgraph HEADERS["Secondary-header codecs"]
            A["PUS-A TC / TM"]
            C["PUS-C TC / TM"]
            TIME["Numeric CUC time"]
        end
        subgraph PROCESSING["Processing and validation"]
            CHECK["Structured validation"]
            SEG["Segmentation + reassembly"]
            STREAM["Stream framing / walking / incremental receive (v2.2)"]
        end
    end

    CAPP --> CORE
    CPPAPP --> CPP
    HOST --> CPP
    CPP --> CORE
    A --> TIME
    C --> TIME
```

### Responsibilities

| Layer | Responsibility | Availability |
| --- | --- | --- |
| C11 core | Caller-owned buffers/views; primary-header and packet encoding/inspection; CRC16 and byte order; PUS-A/PUS-C TC/TM codecs; basic numeric CUC; validation; segmentation/reassembly; stream primitives | Native hosted and MCU, including C-only builds |
| C++17 layer | Owned `Packet` / `Manager` workflows, concrete secondary-header objects, typed parsing, convenience APIs and `Validator` | Enabled by `CCSDSPACK_BUILD_CPP=ON` |
| Host integrations | Configuration loading, encoder/decoder/validator CLI, installed-package consumers | Hosted builds; excluded by `CCSDSPACK_BUILD_MCU=ON` |

## Ownership and processing boundaries

```mermaid
flowchart LR
    RX["Caller-owned RX buffer"] --> VIEW["C packet view / bounded inspection"]
    VIEW -->|"Borrowed spans; no payload copy"| CAPP["C consumer"]
    VIEW -->|"Optional owned parse"| PACKET["C++ Packet"]
    PACKET --> MANAGER["C++ Manager (stream contract)"]
    MANAGER --> APP["Application processing"]

    TX["Application payload"] --> PACKET
    PACKET --> ENCODE["C packet encode / finalize"]
    ENCODE --> WIRE["Wire buffer"]
```

The C view is non-owning: buffers must remain valid while spans are used. C++ `Packet` and `Manager` own application-level state and may allocate. The C++ raw-buffer path avoids an intermediate full-packet transport bridge copy but still performs any copying required for ownership.

C11 implements primary-header, packet, PUS and CUC wire rules. The C++ layer manages object state, application-facing diagnostics and custom-header callbacks. The [protocol authority section](#protocol-authority-and-extension-contracts) defines detailed boundaries; the [processing flow](FLOW.md) describes finalization and readback. [Mission tailoring](MISSION_TAILORING.md) defines secondary-header identity and layout selection.

## Protocol authority and extension contracts

C11 owns the checked wire rules. The C++ layer adapts C structures and diagnostics, manages ownership, configuration syntax, custom headers and transactional assignment. Separate public validation requests and object setters are independent operations; codec paths share the authoritative C predicates. Early object-state checks preserve diagnostic precedence and avoid invoking callbacks for rejected inputs.

Protected PUS identifier helpers accept widths 0, 1, 2 and 4 octets. Invalid input leaves void append output unchanged; scalar reads return zero for invalid spans, widths or absent identifiers. Derived callers requiring explicit failure use the checked codec interfaces or validate before using these compatibility helpers.

Protocol changes preserve independent vectors, bounded failure behavior, native C consumers, MCU compatibility and public error contracts. See the [archived boundary audit](archive/README.md) for the implementation history.

## Build profiles

```mermaid
flowchart TB
    SOURCE["CCSDSPack source"] --> CORE["C11 core"]
    CORE --> CONLY["C-only build / ccsdspack::c"]
    CORE --> CPP["Optional C++17 layer / ccsdspack::CCSDSPack"]
    CPP --> HOST["Hosted tools and configuration"]
    CORE --> MCU["MCU static libraries"]
    CPP --> MCU
```

`CCSDSPACK_BUILD_CPP=OFF` allows a C-only build without a C++ compiler. `CCSDSPACK_BUILD_MCU=ON` excludes host-only tooling; the optional C++ layer may still be built for the MCU target. The C11 interfaces use caller-owned storage; the C++ layer uses owning containers and objects.

See [raw-buffer interfaces](RAW_BUFFERS.md), [PUS tailoring](MISSION_TAILORING.md), [structured validation](VALIDATION.md), [cross-builds](CROSSBUILD.md) and [compliance scope](PUS_CUC_COMPLIANCE.md).

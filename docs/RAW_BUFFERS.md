<!--
Copyright 2025-2026 ExoSpaceLabs
SPDX-License-Identifier: Apache-2.0
-->

# Raw-buffer APIs

[Documentation index](README.md) | [Examples](EXAMPLES.md) | [Error handling](ERROR.md)

CCSDSPack supports both `std::vector<std::uint8_t>` interfaces and pointer-plus-size interfaces for UART, DMA, SpaceWire, TCP, shared memory, device-driver, and bare-metal buffers.

## Implementation boundary

Bounded raw Packet parsing is pointer-native. The C packet view validates framing, declared length, optional CRC16, and packet policy directly over caller-owned input; the C++ `Packet` adapter then copies only state it must own. `Manager::load(pointer, size)` walks non-owning C views and stages the resulting owned packets.

The snippets below are function-body fragments; input arrays, lengths and any configured Manager are supplied by the application. Select matching PEC parameters and header tailoring for the wire stream.

## Declared packet size

`ccsds::buffer::declaredPacketSize()` requires only the six-byte primary header:

```cpp
const auto size = ccsds::buffer::declaredPacketSize(
  primaryHeader, sizeof(primaryHeader));
if (!size) return size.error().code();
```

The result is `6 + Packet Data Length + 1`. The function validates the pointer, six-byte minimum and Packet Version Number. Use bounded parsing for body, CRC and secondary-header validation.

## Generic raw parsing

```cpp
ccsds::Packet packet;
packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::None);

const auto consumed = ccsds::buffer::deserializeBounded(
  packet, rxBuffer, receivedBytes);
if (!consumed) return consumed.error().code();
```

## Typed PUS raw parsing

```cpp
ccsds::Packet packet;
packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
const auto consumed =
  ccsds::buffer::deserializeBounded<ccsds::pus::rev_c::TcHeader>(
    packet, rxBuffer, receivedBytes);
if (!consumed) return consumed.error().code();
```

Optional tailoring can be passed as a constructor argument. This example uses a CRC16 stream with a four-octet implicit CUC timestamp:

```cpp
ccsds::pus::rev_c::TmTailoring tailoring;
tailoring.timestampPresent = true;
tailoring.cuc = {
  ccsds::time::Epoch::Ccsds1958Tai,
  ccsds::time::PFieldMode::Implicit,
  4, 0
};

ccsds::Packet packet;
packet.setPacketErrorControlMode(ccsds::PacketErrorControlMode::CRC16);
const auto consumed =
  ccsds::buffer::deserializeBounded<ccsds::pus::rev_c::TmHeader>(
    packet, rxBuffer, receivedBytes, tailoring);
if (!consumed) return consumed.error().code();
```

The parser validates the concrete header direction against the CCSDS Packet Type. Runtime string selectors remain available for dynamic/configuration-driven parsing. Variable-length custom and opaque headers can supply an explicit header byte count.

## Manager overloads

Use the configured Manager template to generate a stream:

```cpp
if (const auto r = manager.setApplicationData(payload, payloadSize); !r)
  return r.error().code();
```

For reception, choose single-packet ingestion:

```cpp
if (const auto r = manager.addPacketFromBuffer(packetBytes, packetSize); !r)
  return r.error().code();
```

Or load a complete stream transactionally:

```cpp
if (const auto r = manager.load(streamBytes, streamSize); !r)
  return r.error().code();
```

The pointer overloads of `setApplicationData()` and `addPacketFromBuffer()` copy the supplied bytes into a temporary vector before the owning workflow. In v2.2, segmentation copies each planned span directly into its destination Packet; the split-buffer Packet parser stages owned content directly from validated spans. Raw DataField setters check pointer validity and content capacity. Manager inspection uses stateless validation (see [validation](VALIDATION.md)).

## Const Manager views

```cpp
const ccsds::Manager &view = manager;
const ccsds::Packet &packetTemplate = view.getTemplateReference();
const auto &packets = view.getPacketsReference();
const ccsds::Validator &validator = view.getValidatorReference();
```

References borrow Manager-owned state. Retain the Manager and avoid mutations that invalidate the referenced objects or their contents.

## Caller-owned serialization and application-data views

The owning C++ Packet API can serialize directly into a buffer provided by
the application, avoiding an owning return `std::vector`:

```cpp
std::uint8_t output[256]{};
const auto written = packet.serialize(output, sizeof(output));
if (!written) {
  // Handle written.error() before reading the output.
} else {
  // output[0 .. written.value()) holds the serialized packet.
}
```

Serialization performs Packet finalization and capacity checks; the owning C++ layer may allocate while preparing its state.

`ccsds::DataField::getApplicationDataView()` returns a non-owning
`ccsds_buffer_view_t` over its internally owned application-data bytes.
It avoids a copy compared with `getApplicationData()`, but the view is
invalidated when the data is replaced or reallocated, or the owner is
destroyed. Do not retain it across mutations of the owning DataField.

## Integration

These interfaces are available in hosted and `CCSDS_MCU` builds. The [cross-build guide](CROSSBUILD.md) describes target configuration. The [installed raw-buffer examples](../example/README.md) demonstrate transport integration.

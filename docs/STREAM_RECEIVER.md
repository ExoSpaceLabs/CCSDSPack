# Incremental C11 stream receiver (v2.2 development)

[Documentation index](README.md) | [C11 API](C_API.md) | [Framing and Packet PDU profile](CCSDS_133_0_B_2_PROFILE.md)

The new `ccsds_stream_receiver_t` accepts arbitrary-length transport chunks and
emits validated, non-owning Space Packet views from caller-provided scratch
storage. Unlike `ccsds_packet_stream_t`, which walks an existing contiguous
buffer, this receiver maintains state across UART/DMA/serial read boundaries.

## Scope and contract

- Supports CCSDSPack's optional **four-byte big-endian external sync word**
  (`0x1ACFFC1D` by convention). In this API a sync prefix is mandatory; the
  existing unframed `ccsds_packet_stream_t` remains available.
- States: `SEEK_SYNC`, `READ_HEADER`, `READ_BODY`. Searches for exact sync,
  checks the primary header's version and declared length, enforces the caller's
  maximum packet size and validates the complete packet with
  `ccsds_packet_view_parse()` (including CRC16 when selected).
- Never accepts a sync word inside a **currently valid/incomplete packet
  body** as evidence of a new frame. This avoids destroying legitimate data
  containing sync-like bytes. On rejected candidates, rescans their buffered
  suffix for overlapping/new sync markers.
- For an incomplete frame with a *plausible but wrong* length, no receiver can
  reliably tell intentional packet-body bytes from a new sync word without
  further information. The caller should enforce a framing deadline and invoke
  `ccsds_stream_receiver_resync()` if it expires. This explicitly abandons the
  candidate and rescans buffered data; **there is no built-in wall-clock**.
- Packet-level CRC is optional, like in CCSDSPack generally. Without CRC,
  corrupt payloads might look valid; sync recovery cannot guarantee they are
  detected. No PUS-specific parsing, transfer-frame, CFDP or network routing
  is implied.
- No allocation, filesystem, exceptions, locks or RTOS requirements.
  The caller provides a writable buffer of at least `4 + maximum_packet_size`
  bytes. The minimum capacity is 11 octets with `None` and 12 octets with `CRC16`; the maximum accepted packet size is the smaller of capacity minus four and the wire-format maximum. The receiver rejects larger declared packets. Views
  returned by `feed()` point inside that buffer and become invalid on the
  **next** `feed()`, `resync()` or `reset()`.

## Example: fragmented UART input

This complete C11 program feeds a fixed framed packet in two chunks, verifies
the borrowed payload and drains the receiver. The example uses CRC-free
packets; configure matching CRC parameters for a CRC16 stream. A transport
can replace the two calls with its UART/DMA chunk delivery.

<!-- docs-check: c_stream_receiver -->
```c
#include <stddef.h>
#include <stdint.h>
#include <ccsdspack/c/ccsdspack.h>

int main(void) {
    uint8_t storage[64U];
    const uint8_t frame[] = {
        0x1A, 0xCF, 0xFC, 0x1D, 0x01, 0x23,
        0xC0, 0x2A, 0x00, 0x02, 0xAA, 0xBB, 0xCC
    };
    ccsds_stream_receiver_t receiver;
    ccsds_packet_view_t view;
    size_t used = 0U;
    int ready = 0;

    if (ccsds_stream_receiver_init(
            &receiver, storage, sizeof(storage), 0x1ACFFC1DU,
            CCSDS_PACKET_ERROR_CONTROL_NONE, NULL) != CCSDS_STATUS_OK)
        return 1;

    if (ccsds_stream_receiver_feed(
            &receiver, frame, 5U, &used, &view, &ready) != CCSDS_STATUS_OK
            || used != 5U || ready)
        return 2;

    if (ccsds_stream_receiver_feed(
            &receiver, frame + 5U, sizeof(frame) - 5U,
            &used, &view, &ready) != CCSDS_STATUS_OK
            || used != sizeof(frame) - 5U || !ready)
        return 3;

    /* Process or copy the borrowed view before the next receiver call. */
    if (view.primary_header.apid != 0x123U || view.data_field.size != 3U
            || view.data_field.data[0] != 0xAAU
            || view.data_field.data[1] != 0xBBU
            || view.data_field.data[2] != 0xCCU)
        return 4;

    if (ccsds_stream_receiver_feed(
            &receiver, NULL, 0U, &used, &view, &ready) != CCSDS_STATUS_OK
            || used != 0U || ready)
        return 5;
    return 0;
}
```

For arbitrary chunks, advance by `consumed_out` and resubmit any remainder.
A call can deliver at most one packet and may consume zero bytes while
delivering a buffered candidate. Process each ready view synchronously.
Drain with zero-length input until no packet is ready; this also applies
after timeout-driven resynchronization. The output packet is unchanged
unless `ready_out == 1`.

## Recovery and diagnostics

The receiver exposes counters for accepted packets, rejected headers,
rejected complete packets and discarded bytes. Counters are monotonic until
overflow (no automatic reset); `reset()` clears only buffered state.
Malformed headers exceeding configured storage are rejected **before** their
body is buffered, so an attacker cannot cause unbounded allocation.

Regression tests exercise every partial-input boundary, multiple packets in
one chunk, noise before a sync word, valid payloads containing an entire
sync-like framed packet, CRC mismatch followed by recovery, oversized header
rejection, external timeout/resync recovery and minimum-capacity behavior.

## Transport integration

The application owns transport interrupts, DMA/ring buffers and framing deadlines. After resynchronization, call `feed()` with `NULL` and zero input length until `ready_out` is zero, processing each recovered packet before the next call.

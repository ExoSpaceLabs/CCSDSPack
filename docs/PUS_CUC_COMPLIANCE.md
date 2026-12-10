# PUS and CUC compliance profile

The supported normative baseline is ECSS-E-70-41A (30 January 2003), ECSS-E-ST-70-41C (15 April 2016) and CCSDS 301.0-B-4 EC1. The released v2.1.0 and v2.2 development implementations use the same documented field/layout subsets. See the [release claim](../COMPLIANCE.md) and [mission-tailoring guide](MISSION_TAILORING.md) for application APIs and selectors.

## PUS-A coverage

Telecommand coverage includes PUS version 1, acknowledgement bits, service type/subtype, optional source ID, and spare fields.

Telemetry coverage includes PUS version 1, service type/subtype, optional packet subcounter, optional destination ID, optional numeric CUC timestamp, and spare fields.

## PUS-C coverage

Telecommand coverage includes PUS version 2, acknowledgement bits, service type/subtype, fixed two-octet source ID, and spare fields.

Telemetry coverage includes PUS version 2, four-bit time-reference status, service type/subtype, two-octet message-type counter, fixed two-octet destination ID, optional numeric CUC timestamp, and spare fields.

See the [independent acknowledgement evidence](PUS_C_EVIDENCE.md) for all 16 literal PUS-C TC vectors traced to ECSS-E-ST-70-41C §7.4.4.1.

## Numeric CUC subset

The CUC codec supports:

- CCSDS 1958 TAI or agency-defined epoch metadata;
- implicit or explicit basic one-octet P-field;
- 1 to 4 coarse octets;
- 0 to 3 fine octets;
- exact P-field verification and counter-width validation.

The codec stores numeric coarse/fine counters. Calendar conversion, leap-second handling, agency-epoch definition, and time correlation remain outside scope.

## Normative versus codec tailoring boundary

ECSS-E-70-41A (30 January 2003), 5.3.3 and 5.4.3, defines the
direction-specific version-1 fields, including the reserved leading bit
and TM spare nibble. ECSS-E-ST-70-41C (15 April 2016), 7.4.4.1
(Figure 7-9) and 7.4.3.1 (Figure 7-7), defines the version-2 layouts
with fixed 16-bit identifiers. CUC basic field encoding follows CCSDS
301.0-B-4 EC1, 3.1.1 and 3.2.1–3.2.2; extended P-fields and time
correlation are not claimed.

The generic Packet PEC setting does not establish full ECSS compliance:
PUS-A TC requires a mission-selected 16-bit PEC (5.3.3); PUS-C TC
requires a 16-bit checksum selected for the mission (7.4.4.2d–e),
whereas TM checksum use is mission dependent (7.4.3.2).
CRC-disabled TC and non-mission-selected CRC parameters are generic codec
capabilities, not automatically compliant PUS telecommands. ISO checksum
and complete application-service/padding rules are not implemented as
a complete PUS service profile. PUS-C ordinary TM time tagging is
required by 7.4.3.1j–k; timestamp-disabled PUS-C TM is a library layout
option, not the complete unmodified ordinary-TM layout. Mission
tailoring must resolve any deviations explicitly. 

## Supported tailoring and validation

PUS-A supports optional 0/1/2/4-octet identifiers, TM subcounter/time and spare octets as appropriate to the selected direction. PUS-C uses fixed two-octet identifiers, configurable spare octets and the selected TM CUC layout. Checked codecs reject invalid widths, overflowing values, reserved fields, nonzero spares and invalid CUC configurations. Directional header identity is checked against the CCSDS Packet Type.

See [PUS-C independent vectors](PUS_C_EVIDENCE.md) and [validation-code evidence](VALIDATION_EVIDENCE.md) for test traceability, [robustness](ROBUSTNESS.md) for automated gates and the [qualification archive](archive/README.md) for exact-source records. The next release's acceptance is tracked in the [roadmap](V2_2_ROADMAP.md).

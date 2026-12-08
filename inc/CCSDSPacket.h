// Copyright 2025-2026 ExoSpaceLabs
// SPDX-License-Identifier: Apache-2.0

/**
 * @file CCSDSPacket.h
 * @brief CCSDS 133.0-B-2 Space Packet container, parsing, and packet-level error control.
 */
#ifndef CCSDS_PACKET_H
#define CCSDS_PACKET_H

#include <CCSDSResult.h>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "CCSDSHeader.h"
#include "CCSDSDataField.h"
#include "CCSDSPacketTypes.h"
#include "ccsdspack/c/primary_header.h"

namespace ccsds {

  /** @brief Parameters for the optional CCSDSPack packet-level CRC16 trailer. */
  struct CRC16Config {
    std::uint16_t polynomial = 0x1021;
    std::uint16_t initialValue = 0xFFFF;
    std::uint16_t finalXorValue = 0x0000;
  };

  /**
   * @class Packet
   * @brief Owns, serializes, and parses one CCSDS Space Packet PDU.
   *
   * Packet-level policy such as CRC16 remains independent of secondary-header type.
   * Directional secondary headers may report PacketDirection through
   * SecondaryHeaderAbstract::getDirection(); installing one synchronizes the CCSDS
   * primary-header Packet Type. PUS revision/direction and PUS layout tailoring are
   * owned by the concrete PUS secondary-header object rather than by Packet.
   */
  class Packet {
  public:
    Packet() = default;

    ResultBool setPrimaryHeader(PrimaryHeader data);
    [[nodiscard]] ResultBool setPrimaryHeader(std::uint64_t data);
    [[nodiscard]] ResultBool setPrimaryHeader(const std::vector<std::uint8_t> &data);
    void setPrimaryHeader(const Header &header);

    /**
     * @brief Installs a secondary header and synchronizes flag/direction metadata.
     * @note A concrete header direction, when provided, becomes the CCSDS Packet Type.
     */
    [[nodiscard]] ResultBool setSecondaryHeader(
      const std::shared_ptr<SecondaryHeaderAbstract> &header);

    template <typename T>
    ResultBool RegisterSecondaryHeader() {
      FORWARD_RESULT(m_dataField.RegisterSecondaryHeader<T>());
      return true;
    }

    [[nodiscard]] ResultBool setSecondaryHeader(const std::vector<std::uint8_t> &data,
                                                const std::string &headerType);
    [[nodiscard]] ResultBool setSecondaryHeader(const std::uint8_t *pData,
                                                std::size_t sizeData,
                                                const std::string &headerType);
    [[nodiscard]] ResultBool setSecondaryHeader(const std::vector<std::uint8_t> &data);
    [[nodiscard]] ResultBool setSecondaryHeader(const std::uint8_t *pData,
                                                std::size_t sizeData);

    [[nodiscard]] ResultBool setApplicationData(const std::vector<std::uint8_t> &data);
    [[nodiscard]] ResultBool setApplicationData(const std::uint8_t *pData,
                                                std::size_t sizeData);

    void setSequenceFlags(ESequenceFlag flags);
    [[nodiscard]] ResultBool setSequenceCount(std::uint16_t count);
    void setDataFieldSize(std::uint16_t size);
    /** @brief Enable implicit finalization/legacy callback when serializing.
     * @note Disabled mode preserves stored wire fields but rejects stale CRC/length.
     *       Explicit update() still finalizes. No secondary-header callback runs
     *       in disabled mode.
     */
    void setUpdatePacketEnable(bool enable);

    /** @brief Selects packet-level error control independently of PUS/custom headers. */
    void setPacketErrorControlMode(PacketErrorControlMode mode);
    [[nodiscard]] PacketErrorControlMode getPacketErrorControlMode() const {
      return (m_sequenceCounter & PACKET_ERROR_CONTROL_DISABLED_MASK) != 0U
               ? PacketErrorControlMode::None
               : PacketErrorControlMode::CRC16;
    }
    [[nodiscard]] std::uint16_t getPacketErrorControlSize() const {
      return getPacketErrorControlMode() == PacketErrorControlMode::CRC16 ? 2U : 0U;
    }

    /** @brief Returns direction encoded by the CCSDS primary-header Packet Type. */
    [[nodiscard]] PacketDirection getDirection() const noexcept {
      return directionForPacketType(m_primaryHeader.getType());
    }

    /**
     * @brief Parses one packet. If a PUS header is already installed it is used as
     * the parsing prototype, including any optional tailoring.
     */
    [[nodiscard]] ResultBool deserialize(const std::vector<std::uint8_t> &data);
    [[nodiscard]] ResultBool deserialize(const std::uint8_t *data, std::size_t size);

    [[nodiscard]] ResultBool deserialize(const std::vector<std::uint8_t> &data,
                                         const std::string &headerType,
                                         std::int32_t headerSize = -1);
    [[nodiscard]] ResultBool deserialize(const std::uint8_t *data, std::size_t size,
                                         const std::string &headerType,
                                         std::int32_t headerSize = -1);
    [[nodiscard]] ResultBool deserialize(const std::vector<std::uint8_t> &data,
                                         std::uint16_t headerDataSizeBytes);
    [[nodiscard]] ResultBool deserialize(const std::uint8_t *data, std::size_t size,
                                         std::uint16_t headerDataSizeBytes);
    [[nodiscard]] ResultBool deserialize(const std::vector<std::uint8_t> &headerData,
                                         const std::vector<std::uint8_t> &data);

    [[nodiscard]] Result<std::size_t> deserializeBounded(const std::vector<std::uint8_t> &data);
    [[nodiscard]] Result<std::size_t> deserializeBounded(const std::uint8_t *data,
                                                         std::size_t size);
    [[nodiscard]] Result<std::size_t> deserializeBounded(const std::vector<std::uint8_t> &data,
                                                         const std::string &headerType,
                                                         std::int32_t headerSize = -1);
    [[nodiscard]] Result<std::size_t> deserializeBounded(const std::uint8_t *data,
                                                         std::size_t size,
                                                         const std::string &headerType,
                                                         std::int32_t headerSize = -1);
    [[nodiscard]] Result<std::size_t> deserializeBounded(const std::vector<std::uint8_t> &data,
                                                         std::uint16_t headerDataSizeBytes);
    [[nodiscard]] Result<std::size_t> deserializeBounded(const std::uint8_t *data,
                                                         std::size_t size,
                                                         std::uint16_t headerDataSizeBytes);

    /**
     * @brief Typed parse convenience using a default-constructed or explicitly
     * tailored secondary-header prototype.
     *
     * Example: `packet.deserialize<ccsds::pus::rev_c::TmHeader>(wire)`.
     */
    template <typename HeaderT, typename... Args>
    [[nodiscard]] ResultBool deserialize(const std::vector<std::uint8_t> &data,
                                         Args&&... args) {
      const auto result = deserializeBounded<HeaderT>(data, std::forward<Args>(args)...);
      if (!result) return result.error();
      return true;
    }

    template <typename HeaderT, typename... Args>
    [[nodiscard]] ResultBool deserialize(const std::uint8_t *data,
                                         const std::size_t size,
                                         Args&&... args) {
      const auto result = deserializeBounded<HeaderT>(
        data, size, std::forward<Args>(args)...);
      if (!result) return result.error();
      return true;
    }

    /** @brief Typed bounded raw parse returning the number of consumed bytes. */
    template <typename HeaderT, typename... Args>
    [[nodiscard]] Result<std::size_t> deserializeBounded(
        const std::uint8_t *data, const std::size_t size, Args&&... args) {
      static_assert(std::is_base_of<SecondaryHeaderAbstract, HeaderT>::value,
                    "HeaderT must derive from ccsds::SecondaryHeaderAbstract");
      Packet staged = *this;
      auto header = std::make_shared<HeaderT>(std::forward<Args>(args)...);
      const auto attach = staged.setSecondaryHeader(header);
      if (!attach) return attach.error();
      const auto parsed = staged.deserializeBounded(data, size);
      if (!parsed) return parsed.error();
      *this = std::move(staged);
      return parsed.value();
    }

    /** @brief Typed bounded parse returning the number of consumed bytes. */
    template <typename HeaderT, typename... Args>
    [[nodiscard]] Result<std::size_t> deserializeBounded(
        const std::vector<std::uint8_t> &data, Args&&... args) {
      static_assert(std::is_base_of<SecondaryHeaderAbstract, HeaderT>::value,
                    "HeaderT must derive from ccsds::SecondaryHeaderAbstract");
      Packet staged = *this;
      auto header = std::make_shared<HeaderT>(std::forward<Args>(args)...);
      const auto attach = staged.setSecondaryHeader(header);
      if (!attach) return attach.error();
      const auto parsed = staged.deserializeBounded(data);
      if (!parsed) return parsed.error();
      *this = std::move(staged);
      return parsed.value();
    }

    std::uint64_t getPrimaryHeader64bit();
    [[nodiscard]] std::uint64_t getPrimaryHeader64bit() const;
    /**
     * @brief Returns the serialized packet length saturated to UINT16_MAX.
     *
     * This compatibility accessor cannot represent the largest legal CCSDS Space
     * Packet (65542 bytes including the six-octet primary header). Use
     * getSerializedSize() when the exact wire size is required.
     */
    std::uint16_t getFullPacketLength();
    [[nodiscard]] std::uint16_t getFullPacketLength() const;
    /** @brief Returns the exact serialized wire size as size_t. */
    [[nodiscard]] std::size_t getSerializedSize() const {
      return 6U + static_cast<std::size_t>(m_dataField.getDataFieldUsedBytesSize())
             + static_cast<std::size_t>(getPacketErrorControlSize());
    }

    /** @brief Serialize, finalizing when dirty/aliased; never emit stale manual CRC/length. */
    [[nodiscard]] ResultBuffer serialize();
    /** @brief Serializes directly into caller-owned storage and returns bytes written. */
    [[nodiscard]] Result<std::size_t> serialize(std::uint8_t *output,
                                                std::size_t capacity);
    /**
     * @brief Produce a freshly finalized wire snapshot without mutating this Packet
     *        or invoking custom secondary-header update callbacks.
     *
     * This view is suitable for read-style Manager output. It uses the currently
     * serialized secondary-header bytes and current primary-header fields.
     */
    [[nodiscard]] ResultBuffer serializeSnapshot() const;
    [[nodiscard]] Result<std::size_t> serializeSnapshot(
      std::uint8_t *output, std::size_t capacity) const;

    std::vector<std::uint8_t> getPrimaryHeaderBytes();
    [[nodiscard]] std::vector<std::uint8_t> getPrimaryHeaderBytes() const;
    std::shared_ptr<SecondaryHeaderAbstract> getSecondaryHeader();
    [[nodiscard]] std::shared_ptr<const SecondaryHeaderAbstract> getSecondaryHeader() const;
    std::vector<std::uint8_t> getSecondaryHeaderBytes();
    [[nodiscard]] std::vector<std::uint8_t> getSecondaryHeaderBytes() const;
    std::vector<std::uint8_t> getApplicationDataBytes();
    [[nodiscard]] std::vector<std::uint8_t> getApplicationDataBytes() const;
    std::vector<std::uint8_t> getFullDataFieldBytes();
    [[nodiscard]] std::vector<std::uint8_t> getFullDataFieldBytes() const;
    std::vector<std::uint8_t> getCRCVectorBytes();
    [[nodiscard]] std::vector<std::uint8_t> getCRCVectorBytes() const;
    std::uint16_t getCRC();
    [[nodiscard]] std::uint16_t getCRC() const;
    [[nodiscard]] std::uint16_t getDataFieldMaximumSize() const;
    bool getSecondaryHeaderFlag();
    [[nodiscard]] bool getSecondaryHeaderFlag() const;

    DataField &getDataField();
    [[nodiscard]] const DataField &getDataField() const;
    Header &getPrimaryHeader();
    [[nodiscard]] const Header &getPrimaryHeader() const;

    /** @brief CRC parameters used by finalization, parsing and validation. */
    [[nodiscard]] CRC16Config getCrcConfig() const noexcept { return m_CRC16Config; }

    void setCrcConfig(const CRC16Config crcConfig) {
      m_CRC16Config = crcConfig;
      m_wireFinalized = false;
    }
    void setCrcConfig(const std::uint16_t polynomial,
                      const std::uint16_t initialValue,
                      const std::uint16_t finalXorValue) {
      m_CRC16Config = {polynomial, initialValue, finalXorValue};
      m_wireFinalized = false;
    }

    /** @brief Explicitly finalize from current data/headers using C11 (even in manual mode).
     *
     * In auto-update mode, a pending legacy secondary-header callback may run.
     * The operation is not a general-purpose transaction for user callbacks.
     */
    [[nodiscard]] ResultBool update();
#ifndef CCSDS_MCU
    /** @brief Loads hosted packet configuration from a file. Not available in MCU builds. */
    /** @brief Load a hosted config transactionally; leave Packet unchanged on error. */
    ResultBool loadFromConfigFile(const std::string &configPath);
    /** @brief Stage configuration changes then commit only when all checks pass. */
    ResultBool loadFromConfig(const ccsds::Config &cfg);
#endif

  private:
    // Commit only after the parser-specific checks and staging have succeeded.
    void commitParsedPacket(const Header &header, DataField &&dataField,
                            std::uint16_t receivedCRC);
    void syncSequenceCountFromHeader() noexcept;
    [[nodiscard]] Result<std::size_t> deserializeBoundedWithSecondaryHeader(
      const std::uint8_t *data,
      std::size_t size,
      const std::shared_ptr<SecondaryHeaderAbstract> &prototype,
      std::int32_t customHeaderSize = -1);
#ifndef CCSDS_MCU
    /** @brief Apply hosted config to a private staged packet only. */
    [[nodiscard]] ResultBool loadFromConfigInPlace(const ccsds::Config &cfg);
#endif
    [[nodiscard]] ResultBool finalizeDataFieldParts(
      const std::vector<std::uint8_t> &secondaryHeader,
      ccsds_buffer_view_t applicationData);
    /** @brief Check that disabled-auto-update wire fields already match current data. */
    [[nodiscard]] ResultBool validateManualFinalization() const;
    /** @brief Encode current checked/finalized fields without callbacks or recomputation. */
    [[nodiscard]] Result<std::size_t> serializePrepared(
      std::uint8_t *output, std::size_t capacity) const;

    /** @brief Cached finalization is safe only when no mutable subobject can
     *         have escaped and no externally mutable secondary header is held.
     * The public Packet/DataField/header accessors remain API-compatible.
     */
    [[nodiscard]] bool canReuseFinalization() const noexcept {
      return m_wireFinalized && !m_mutableStateExposed
             && !m_dataField.getSecondaryHeaderFlag();
    }

    static constexpr std::uint16_t SEQUENCE_COUNT_MASK = CCSDS_SEQUENCE_COUNT_MAX;
    static constexpr std::uint16_t PACKET_ERROR_CONTROL_DISABLED_MASK = 0x8000U;

    Header m_primaryHeader{};
    DataField m_dataField{};
    std::uint16_t m_CRC16{};
    CRC16Config m_CRC16Config;
    bool m_enableUpdatePacket{true};
    bool m_wireFinalized{false};
    bool m_mutableStateExposed{false};
    std::uint16_t m_sequenceCounter{0};
  };
}

#endif // CCSDS_PACKET_H

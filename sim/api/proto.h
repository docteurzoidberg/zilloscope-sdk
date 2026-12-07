// Protocol Buffers, as much as the API needs: written by hand, without generated code.
#pragma once

#include <cstddef>
#include <cstdint>

// Writes the fields of one message into a fixed buffer. Fields at their default
// value are left out, as proto3 does. An overflow is kept in ok() and stops writing.
class ProtoWriter {
public:
  ProtoWriter(uint8_t* buffer, size_t capacity);

  void uint32Field(uint32_t field, uint32_t value);
  // A negative value takes 10 bytes, sign-extended to 64 bits, as protobuf's int32
  void int32Field(uint32_t field, int32_t value);
  void boolField(uint32_t field, bool value);
  void floatField(uint32_t field, float value);
  // Written even at 0, as api.proto asks for entity keys
  void fixed32Field(uint32_t field, uint32_t value);
  void stringField(uint32_t field, const char* text);
  void bytesField(uint32_t field, const uint8_t* bytes, size_t length);
  // A nested message, already written with another ProtoWriter
  void messageField(uint32_t field, const ProtoWriter& message);

  bool ok() const { return ok_; }
  size_t length() const { return length_; }
  const uint8_t* data() const { return buffer_; }

private:
  void tag(uint32_t field, uint8_t wireType);
  void varint(uint64_t value);
  void raw(const void* bytes, size_t length);

  uint8_t* buffer_;
  size_t capacity_;
  size_t length_ = 0;
  bool ok_ = true;
};

// Walks the fields of one message. Unknown fields are skipped by the caller,
// which simply ignores them.
class ProtoReader {
public:
  enum WireType : uint8_t {
    Varint = 0,
    Fixed64 = 1,
    LengthDelimited = 2,
    Fixed32 = 5,
  };

  ProtoReader(const uint8_t* data, size_t length);

  // Moves to the next field. False at the end, or on a malformed message.
  bool next();
  bool failed() const { return failed_; }

  uint32_t field() const { return field_; }
  uint8_t wireType() const { return wireType_; }

  uint64_t varint() const { return value_; }
  uint32_t uint32() const { return static_cast<uint32_t>(value_); }
  bool boolean() const { return value_ != 0; }
  float float32() const;
  const uint8_t* bytes() const { return bytes_; }
  size_t bytesLength() const { return static_cast<size_t>(value_); }
  // Copies a string field, cut to fit, always ending with a NUL.
  void copyString(char* out, size_t capacity) const;

private:
  bool readVarint(uint64_t* value);

  const uint8_t* data_;
  size_t length_;
  size_t position_ = 0;
  bool failed_ = false;
  uint32_t field_ = 0;
  uint8_t wireType_ = 0;
  uint64_t value_ = 0;
  const uint8_t* bytes_ = nullptr;
};

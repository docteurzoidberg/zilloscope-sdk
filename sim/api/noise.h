// Copied from tiny-engineer-remastered firmware/voice/src/noise.h (commit d558d8d), unchanged unless noted.
// Encryption of the native API: Noise_NNpsk0_25519_ChaChaPoly_SHA256, as ESPHome and
// aioesphomeapi speak it. Written from the Noise specification, revision 34, with
// ESPHome's api_frame_helper_noise.cpp for the framing. The robot is the responder:
//   -> psk, e
//   <- e, ee
// The primitives come from the HAL (hal::x25519, hal::sha256*, hal::aead*).
#pragma once

#include <cstddef>
#include <cstdint>

constexpr size_t kNoiseKeySize = 32;
constexpr size_t kNoiseTagSize = 16;
// Each handshake message: an ephemeral key, then the tag of an empty payload
constexpr size_t kNoiseHandshakeMessage = kNoiseKeySize + kNoiseTagSize;

// One direction of an established session. The nonce counts the messages.
class NoiseCipher {
public:
  void init(const uint8_t* key);
  void clear();
  // Encrypts `length` bytes in place, and writes the tag after them.
  void seal(uint8_t* data, size_t length);
  // Decryption of one message in pieces, on `slot` of the HAL
  void openBegin(int slot);
  void openUpdate(int slot, const uint8_t* in, size_t length, uint8_t* out);
  bool openFinish(int slot, const uint8_t* tag);

private:
  void nonce(uint8_t* out) const;

  uint8_t key_[kNoiseKeySize] = {};
  uint64_t counter_ = 0;
};

// The responder's side of the handshake
class NoiseResponder {
public:
  // The prologue is "NoiseAPIInit", then the client's hello frame: its length on two
  // bytes, big-endian, and its body.
  void begin(const uint8_t* hello, size_t helloLength, const uint8_t* psk);
  // The initiator's message, without the status byte. False on a wrong key: the tag of
  // its payload does not match.
  bool read(int slot, const uint8_t* message, size_t length);
  // The reply, kNoiseHandshakeMessage bytes, then the session's two ciphers.
  bool write(uint8_t* out, NoiseCipher* receive, NoiseCipher* send);
  // Wipes the secrets
  void clear();

private:
  void mixHash(const uint8_t* data, size_t length);
  void mixKey(const uint8_t* input, size_t length);

  uint8_t chainingKey_[kNoiseKeySize] = {};
  uint8_t hash_[kNoiseKeySize] = {};
  uint8_t key_[kNoiseKeySize] = {};
  uint8_t psk_[kNoiseKeySize] = {};
  uint8_t remoteEphemeral_[kNoiseKeySize] = {};
};

// The key of Home Assistant, as NoiseEncryptionSetKeyRequest gives it: 32 bytes in
// base64, 44 characters with the padding. False for any other length.
bool noiseDecodeKey(const uint8_t* text, size_t length, uint8_t* key);

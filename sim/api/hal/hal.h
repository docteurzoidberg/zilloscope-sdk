// Cryptography the API files expect from tiny-engineer's HAL (same declarations). Implemented for the simulator
// in ../../port/crypto.cpp, from Node's crypto module.
#pragma once

#include <cstddef>
#include <cstdint>

namespace hal {

void cryptoRandom(uint8_t* out, size_t length);
// X25519: the public key of `secret` when `peer` is null, else the shared secret. False on a low-order point.
bool x25519(const uint8_t* secret, const uint8_t* peer, uint8_t* out);
// SHA-256, in pieces, one hash at a time
void sha256Begin();
void sha256Update(const uint8_t* data, size_t length);
void sha256Finish(uint8_t* out);
// ChaCha20-Poly1305 of RFC 8439. Writes `length` bytes, then the tag, at `out`, which
// may be `in`.
void aeadSeal(const uint8_t* key, const uint8_t* nonce, const uint8_t* ad, size_t adLength, const uint8_t* in,
              size_t length, uint8_t* out);
// Decryption of one message in pieces, so that a long one needs no buffer of its size:
// begin, updates, then finish, which checks the tag. Nothing decrypted may be trusted
// before. One message at a time per slot. `out` may be `in`.
constexpr int kCryptoSlots = 2;
void aeadOpenBegin(int slot, const uint8_t* key, const uint8_t* nonce, const uint8_t* ad, size_t adLength);
void aeadOpenUpdate(int slot, const uint8_t* in, size_t length, uint8_t* out);
bool aeadOpenFinish(int slot, const uint8_t* tag);

}  // namespace hal

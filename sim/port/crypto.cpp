// Copied from tiny-engineer-remastered firmware/ports/sim/crypto.cpp (commit d558d8d); hooks renamed zsCrypto.
// Cryptography of the HAL in the simulator: Node's crypto module, through the hooks
// that the server hands to the module as `zsCrypto` (web/simulator/server/crypto.ts).
// Random bytes come from there too, not from the seed of hal::random32(): the keys of
// a session must not be guessable.
#include <emscripten/emscripten.h>

#include "../api/hal/hal.h"

// `in` is a keyword of JavaScript: the parameters are named `input` there.
// clang-format off
EM_JS(void, js_crypto_random, (uint8_t* out, size_t length), {
  Module.zsCrypto.random(HEAPU8.subarray(out, out + length));
});

EM_JS(int, js_x25519, (const uint8_t* secret, const uint8_t* peer, uint8_t* out), {
  const result = Module.zsCrypto.x25519(HEAPU8.slice(secret, secret + 32), peer ? HEAPU8.slice(peer, peer + 32) : null);
  if (!result) return 0;
  HEAPU8.set(result, out);
  return 1;
});

EM_JS(void, js_sha256_begin, (), {
  Module.zsCrypto.sha256Begin();
});

EM_JS(void, js_sha256_update, (const uint8_t* data, size_t length), {
  Module.zsCrypto.sha256Update(HEAPU8.slice(data, data + length));
});

EM_JS(void, js_sha256_finish, (uint8_t* out), {
  HEAPU8.set(Module.zsCrypto.sha256Finish(), out);
});

EM_JS(void, js_aead_seal, (const uint8_t* key, const uint8_t* nonce, const uint8_t* ad, size_t adLength,
                           const uint8_t* input, size_t length, uint8_t* out), {
  const sealed = Module.zsCrypto.aeadSeal(HEAPU8.slice(key, key + 32), HEAPU8.slice(nonce, nonce + 12),
                                          HEAPU8.slice(ad, ad + adLength), HEAPU8.slice(input, input + length));
  HEAPU8.set(sealed, out);
});

EM_JS(void, js_aead_open_begin, (int slot, const uint8_t* key, const uint8_t* nonce, const uint8_t* ad,
                                 size_t adLength), {
  Module.zsCrypto.aeadOpenBegin(slot, HEAPU8.slice(key, key + 32), HEAPU8.slice(nonce, nonce + 12),
                                HEAPU8.slice(ad, ad + adLength));
});

EM_JS(void, js_aead_open_update, (int slot, const uint8_t* input, size_t length, uint8_t* out), {
  HEAPU8.set(Module.zsCrypto.aeadOpenUpdate(slot, HEAPU8.slice(input, input + length)), out);
});

EM_JS(int, js_aead_open_finish, (int slot, const uint8_t* tag), {
  return Module.zsCrypto.aeadOpenFinish(slot, HEAPU8.slice(tag, tag + 16)) ? 1 : 0;
});
// clang-format on

namespace hal {

void cryptoRandom(uint8_t* out, size_t length) {
  js_crypto_random(out, length);
}

bool x25519(const uint8_t* secret, const uint8_t* peer, uint8_t* out) {
  return js_x25519(secret, peer, out) != 0;
}

void sha256Begin() {
  js_sha256_begin();
}

void sha256Update(const uint8_t* data, size_t length) {
  js_sha256_update(data, length);
}

void sha256Finish(uint8_t* out) {
  js_sha256_finish(out);
}

void aeadSeal(const uint8_t* key, const uint8_t* nonce, const uint8_t* ad, size_t adLength, const uint8_t* in,
              size_t length, uint8_t* out) {
  js_aead_seal(key, nonce, ad, adLength, in, length, out);
}

void aeadOpenBegin(int slot, const uint8_t* key, const uint8_t* nonce, const uint8_t* ad, size_t adLength) {
  js_aead_open_begin(slot, key, nonce, ad, adLength);
}

void aeadOpenUpdate(int slot, const uint8_t* in, size_t length, uint8_t* out) {
  js_aead_open_update(slot, in, length, out);
}

bool aeadOpenFinish(int slot, const uint8_t* tag) {
  return js_aead_open_finish(slot, tag) != 0;
}

}  // namespace hal

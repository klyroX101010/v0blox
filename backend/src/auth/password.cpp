#include "v0blox/auth/password.hpp"

#include <argon2.h>

#include <stdexcept>
#include <vector>

#include "v0blox/core/util.hpp"

namespace v0blox {

std::string PasswordHasher::hash(std::string_view password) const {
  std::vector<std::uint8_t> salt(params_.saltLength);
  util::fillRandom(salt.data(), salt.size());

  const std::size_t encodedLen = argon2_encodedlen(params_.iterations, params_.memoryKib, params_.parallelism,
                                                   params_.saltLength, params_.hashLength, Argon2_id);
  std::vector<char> out(encodedLen);
  const int rc = argon2id_hash_encoded(params_.iterations, params_.memoryKib, params_.parallelism, password.data(),
                                       password.size(), salt.data(), salt.size(), params_.hashLength, out.data(),
                                       out.size());
  if (rc != ARGON2_OK) {
    throw std::runtime_error(std::string("argon2id_hash_encoded failed: ") + argon2_error_message(rc));
  }
  return std::string(out.data());
}

bool PasswordHasher::verify(std::string_view password, std::string_view encodedHash) const {
  if (encodedHash.empty()) return false;
  std::string encoded(encodedHash);
  const int rc = argon2id_verify(encoded.c_str(), password.data(), password.size());
  return rc == ARGON2_OK;
}

}  // namespace v0blox

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace v0blox {

// Argon2id password hashing with an encoded parameter string stored per password:
//   $argon2id$v=19$m=19456,t=2,p=1$<salt>$<hash>
class PasswordHasher {
 public:
  struct Params {
    std::uint32_t memoryKib = 19456;  // 19 MiB
    std::uint32_t iterations = 2;
    std::uint32_t parallelism = 1;
    std::uint32_t hashLength = 32;
    std::uint32_t saltLength = 16;
  };

  PasswordHasher() : params_(Params{}) {}
  explicit PasswordHasher(Params params) : params_(params) {}

  // Returns the encoded hash. Throws std::runtime_error on hashing failure.
  std::string hash(std::string_view password) const;

  // Verifies a password against an encoded hash. Returns false for malformed hashes.
  bool verify(std::string_view password, std::string_view encodedHash) const;

  const Params& params() const { return params_; }

 private:
  Params params_;
};

}  // namespace v0blox

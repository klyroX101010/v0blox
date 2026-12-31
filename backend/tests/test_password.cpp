#include <doctest/doctest.h>

#include "v0blox/auth/password.hpp"
#include "v0blox/core/util.hpp"

using namespace v0blox;

namespace {
PasswordHasher fastHasher() {
  return PasswordHasher(PasswordHasher::Params{1024, 1, 1, 32, 16});
}
}  // namespace

TEST_SUITE("password hashing") {
  TEST_CASE("produces an encoded argon2id hash that verifies") {
    PasswordHasher hasher = fastHasher();
    const std::string encoded = hasher.hash("correct horse battery staple");
    CHECK(encoded.rfind("$argon2id$v=19$m=1024,t=1,p=1$", 0) == 0);
    CHECK(hasher.verify("correct horse battery staple", encoded));
    CHECK_FALSE(hasher.verify("wrong password", encoded));
  }

  TEST_CASE("uses a fresh salt for every hash") {
    PasswordHasher hasher = fastHasher();
    const std::string a = hasher.hash("same password");
    const std::string b = hasher.hash("same password");
    CHECK(a != b);
    CHECK(hasher.verify("same password", a));
    CHECK(hasher.verify("same password", b));
  }

  TEST_CASE("handles unicode, long passwords and malformed hashes") {
    PasswordHasher hasher = fastHasher();
    const std::string unicode = "pässwörd-密码-🔒";
    const std::string encoded = hasher.hash(unicode);
    CHECK(hasher.verify(unicode, encoded));
    CHECK_FALSE(hasher.verify("passwörd-密码-🔒", encoded));

    const std::string longPassword(128, 'x');
    CHECK(hasher.verify(longPassword, hasher.hash(longPassword)));

    CHECK_FALSE(hasher.verify("anything", ""));
    CHECK_FALSE(hasher.verify("anything", "not-a-hash"));
    CHECK_FALSE(hasher.verify("anything", "$argon2id$broken"));
  }

  TEST_CASE("empty password can be hashed and verified") {
    PasswordHasher hasher = fastHasher();
    const std::string encoded = hasher.hash("");
    CHECK(hasher.verify("", encoded));
    CHECK_FALSE(hasher.verify("x", encoded));
  }
}

#include <doctest/doctest.h>

#include <atomic>
#include <set>
#include <thread>
#include <vector>

#include "v0blox/core/rate_limiter.hpp"
#include "v0blox/core/thread_pool.hpp"
#include "v0blox/core/util.hpp"
#include "v0blox/core/validation.hpp"

using namespace v0blox;

TEST_SUITE("util") {
  TEST_CASE("string helpers") {
    CHECK(util::toLower("AbC-Def_123") == "abc-def_123");
    CHECK(util::trim("  hello \t\n") == "hello");
    CHECK(util::trim("   ").empty());
    CHECK(util::startsWith("/api/v1", "/api"));
    CHECK_FALSE(util::startsWith("/api", "/api/v1"));
    CHECK(util::endsWith("index.html", ".html"));
    CHECK(util::replaceAll("a-b-c", "-", "::") == "a::b::c");
  }

  TEST_CASE("base64url round trip without padding") {
    for (std::size_t len = 0; len < 40; ++len) {
      std::vector<std::uint8_t> data(len);
      for (std::size_t i = 0; i < len; ++i) data[i] = static_cast<std::uint8_t>((i * 37 + 11) & 0xFF);
      const std::string encoded = util::base64UrlEncode(data);
      CHECK(encoded.find('=') == std::string::npos);
      CHECK(encoded.find('+') == std::string::npos);
      CHECK(encoded.find('/') == std::string::npos);
      auto decoded = util::base64UrlDecode(encoded);
      REQUIRE(decoded.has_value());
      CHECK(std::vector<std::uint8_t>(decoded->begin(), decoded->end()) == data);
    }
  }

  TEST_CASE("base64url rejects invalid input") {
    CHECK_FALSE(util::base64UrlDecode("a").has_value());      // impossible length
    CHECK_FALSE(util::base64UrlDecode("ab+/").has_value());   // standard base64 chars are not accepted
    CHECK_FALSE(util::base64UrlDecode("abc=").has_value());   // padding not accepted
    CHECK_FALSE(util::base64UrlDecode("ab").has_value());     // non-zero trailing bits
  }

  TEST_CASE("urlDecode") {
    CHECK(util::urlDecode("/api/v1/users/me").value() == "/api/v1/users/me");
    CHECK(util::urlDecode("/users/hello%20world").value() == "/users/hello world");
    CHECK(util::urlDecode("a%2Fb").value() == "a/b");
    CHECK_FALSE(util::urlDecode("%zz").has_value());
    CHECK_FALSE(util::urlDecode("abc%2").has_value());
  }

  TEST_CASE("random tokens are unique and long enough") {
    std::set<std::string> tokens;
    for (int i = 0; i < 200; ++i) {
      std::string t = util::randomToken(32);
      CHECK(t.size() == 43);
      tokens.insert(t);
    }
    CHECK(tokens.size() == 200);
  }

  TEST_CASE("blake2b256Hex is deterministic and 64 hex chars") {
    const std::string a = util::blake2b256Hex("v0blox");
    const std::string b = util::blake2b256Hex("v0blox");
    const std::string c = util::blake2b256Hex("v0bloc");
    CHECK(a == b);
    CHECK(a != c);
    CHECK(a.size() == 64);
    for (char ch : a) CHECK(((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f')));
  }

  TEST_CASE("constant time equals") {
    CHECK(util::constantTimeEquals("secret", "secret"));
    CHECK_FALSE(util::constantTimeEquals("secret", "secreX"));
    CHECK_FALSE(util::constantTimeEquals("secret", "secre"));
  }

  TEST_CASE("iso8601 round trip") {
    const std::int64_t t = 1735603200;  // 2024-12-31T00:00:00Z
    const std::string iso = util::formatIso8601(t);
    CHECK(iso == "2024-12-31T00:00:00Z");
    CHECK(util::parseIso8601(iso) == t);
    CHECK_THROWS(util::parseIso8601("not-a-date"));
  }

  TEST_CASE("parseInt64 / parseUInt64") {
    CHECK(util::parseInt64("123").value() == 123);
    CHECK(util::parseInt64("-5").value() == -5);
    CHECK_FALSE(util::parseInt64("12x").has_value());
    CHECK_FALSE(util::parseInt64("").has_value());
    CHECK(util::parseUInt64("18446744073709551615").has_value());
    CHECK_FALSE(util::parseUInt64("-1").has_value());
  }
}

TEST_SUITE("validation") {
  TEST_CASE("username") {
    CHECK_FALSE(validation::username("alice_01").has_value());
    CHECK(validation::username("ab").has_value());          // too short
    CHECK(validation::username("1alice").has_value());      // must start with a letter
    CHECK(validation::username("alice-bob").has_value());   // hyphen not allowed
    CHECK(validation::username("alice bob").has_value());
    CHECK(validation::username(std::string(21, 'a')).has_value());
    CHECK_FALSE(validation::username(std::string(20, 'a')).has_value());
  }

  TEST_CASE("email") {
    CHECK_FALSE(validation::email("player@v0blox.example").has_value());
    CHECK_FALSE(validation::email("a.b+c@sub.example.org").has_value());
    CHECK(validation::email("no-at-sign").has_value());
    CHECK(validation::email("a@b").has_value());
    CHECK(validation::email("a@@b.com").has_value());
    CHECK(validation::email("a b@c.com").has_value());
    CHECK(validation::email("").has_value());
  }

  TEST_CASE("password") {
    CHECK_FALSE(validation::password("correct horse").has_value());
    CHECK(validation::password("short").has_value());
    CHECK(validation::password(" leading-space").has_value());
    CHECK(validation::password("trailing-space ").has_value());
    CHECK(validation::password(std::string(129, 'x')).has_value());
    CHECK_FALSE(validation::password(std::string(128, 'x')).has_value());
  }

  TEST_CASE("display name, bio, avatar colour") {
    CHECK_FALSE(validation::displayName("Alice").has_value());
    CHECK(validation::displayName("   ").has_value());
    CHECK(validation::displayName(std::string(41, 'x')).has_value());
    CHECK_FALSE(validation::displayName(std::string(40, 'x')).has_value());
    CHECK(validation::displayName("bad\x01name").has_value());

    CHECK_FALSE(validation::bio("Hello\nWorld").has_value());
    CHECK(validation::bio(std::string(301, 'x')).has_value());

    CHECK_FALSE(validation::avatarColor("#6366F1").has_value());
    CHECK_FALSE(validation::avatarColor("#abcdef").has_value());
    CHECK(validation::avatarColor("6366F1").has_value());
    CHECK(validation::avatarColor("#6366F").has_value());
    CHECK(validation::avatarColor("#6366GG").has_value());
  }

  TEST_CASE("field errors keep the first message") {
    validation::FieldErrors errors;
    errors.add("email", "first");
    errors.add("email", "second");
    CHECK(errors.toJson()["email"] == "first");
  }
}

TEST_SUITE("rate limiter") {
  TEST_CASE("allows up to the limit per window") {
    RateLimiter limiter;
    for (int i = 0; i < 3; ++i) CHECK(limiter.allow("k", 3, 60));
    CHECK_FALSE(limiter.allow("k", 3, 60));
    CHECK(limiter.allow("other", 3, 60));  // independent keys
    limiter.reset();
    CHECK(limiter.allow("k", 3, 60));
  }
}

TEST_SUITE("thread pool") {
  TEST_CASE("executes all tasks") {
    ThreadPool pool(3);
    std::atomic<int> counter{0};
    for (int i = 0; i < 100; ++i) pool.enqueue([&] { ++counter; });
    pool.shutdown();
    CHECK(counter.load() == 100);
  }

  TEST_CASE("a throwing task does not kill workers") {
    ThreadPool pool(1);
    std::atomic<int> counter{0};
    pool.enqueue([] { throw std::runtime_error("boom"); });
    pool.enqueue([&] { ++counter; });
    pool.shutdown();
    CHECK(counter.load() == 1);
  }
}

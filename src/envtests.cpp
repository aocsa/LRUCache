// Tests for EnvConfig.hpp. Build and run with: make -C src test
#include <iostream>
#include <string>
#include <stdexcept>
#include <cstdlib>
#include "EnvConfig.hpp"

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                     \
  do {                                                                  \
    ++checks;                                                           \
    if (!(cond)) {                                                      \
      ++failures;                                                       \
      std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: "    \
                << #cond << "\n";                                       \
    }                                                                   \
  } while (0)

static void testParseValid()
{
  long long out = -1;
  CHECK(parseBoundedInt("42", 1, 100, out));
  CHECK(out == 42);
  CHECK(parseBoundedInt("1", 1, 100, out));
  CHECK(out == 1);
  CHECK(parseBoundedInt("100", 1, 100, out));
  CHECK(out == 100);
  CHECK(parseBoundedInt("0", 0, 86400000, out));
  CHECK(out == 0);
  CHECK(parseBoundedInt("86400000", 0, 86400000, out));
  CHECK(out == 86400000);
  CHECK(parseBoundedInt("007", 1, 100, out));
  CHECK(out == 7);
  CHECK(parseBoundedInt("9223372036854775807", 0, 9223372036854775807LL, out));
  CHECK(out == 9223372036854775807LL);
}

static void testParseOutOfRange()
{
  long long out = 77;
  CHECK(!parseBoundedInt("0", 1, 100, out));
  CHECK(!parseBoundedInt("101", 1, 100, out));
  CHECK(!parseBoundedInt("1000001", 1, 1000000, out));
  CHECK(!parseBoundedInt("86400001", 0, 86400000, out));
  CHECK(out == 77); // untouched on failure
}

static void testParseMalformed()
{
  long long out = 77;
  CHECK(!parseBoundedInt("", 0, 100, out));
  CHECK(!parseBoundedInt(nullptr, 0, 100, out));
  CHECK(!parseBoundedInt("12x", 0, 100, out));
  CHECK(!parseBoundedInt("-1", -10, 100, out));
  CHECK(!parseBoundedInt("+1", 0, 100, out));
  CHECK(!parseBoundedInt(" 1", 0, 100, out));
  CHECK(!parseBoundedInt("1 ", 0, 100, out));
  CHECK(!parseBoundedInt("abc", 0, 100, out));
  CHECK(out == 77);
}

static void testParseOverflow()
{
  long long out = 77;
  CHECK(!parseBoundedInt("99999999999999999999", 0, 9223372036854775807LL, out));
  CHECK(!parseBoundedInt("9223372036854775808", 0, 9223372036854775807LL, out));
  CHECK(out == 77);
}

static const char *TEST_VAR = "LRUCACHE_ENVTESTS_VAR";

static bool throwsNaming(const char *value)
{
  setenv(TEST_VAR, value, 1);
  try
  {
    readEnvSetting(TEST_VAR, 3, 1, 1000000);
  }
  catch (const std::runtime_error &e)
  {
    return std::string(e.what()).find(TEST_VAR) != std::string::npos;
  }
  return false;
}

static void testReadEnvSetting()
{
  unsetenv(TEST_VAR);
  CHECK(readEnvSetting(TEST_VAR, 3, 1, 1000000) == 3);

  setenv(TEST_VAR, "17", 1);
  CHECK(readEnvSetting(TEST_VAR, 3, 1, 1000000) == 17);

  CHECK(throwsNaming("abc"));
  CHECK(throwsNaming(""));
  CHECK(throwsNaming("-5"));
  CHECK(throwsNaming("0"));
  CHECK(throwsNaming("99999999999999999999"));

  // both bounds of the real demo ranges are accepted through the environment
  setenv(TEST_VAR, "1", 1);
  CHECK(readEnvSetting(TEST_VAR, 3, 1, 1000000) == 1);
  setenv(TEST_VAR, "1000000", 1);
  CHECK(readEnvSetting(TEST_VAR, 3, 1, 1000000) == 1000000);
  setenv(TEST_VAR, "0", 1);
  CHECK(readEnvSetting(TEST_VAR, 5, 0, 86400000) == 0);
  setenv(TEST_VAR, "86400000", 1);
  CHECK(readEnvSetting(TEST_VAR, 5, 0, 86400000) == 86400000);

  CHECK(throwsNaming("1000001"));
  CHECK(throwsNaming("12x"));
  CHECK(throwsNaming("+1"));
  CHECK(throwsNaming(" 1"));

  // the message names the actual variable, not a fixed one
  setenv("LRUCACHE_TTL_MS_ENVTEST", "-5", 1);
  try
  {
    readEnvSetting("LRUCACHE_TTL_MS_ENVTEST", 0, 0, 86400000);
    CHECK(false);
  }
  catch (const std::runtime_error &e)
  {
    std::string what(e.what());
    CHECK(what.find("LRUCACHE_TTL_MS_ENVTEST") != std::string::npos);
    CHECK(what.find("-5") != std::string::npos);
  }
  unsetenv("LRUCACHE_TTL_MS_ENVTEST");

  setenv(TEST_VAR, "abc", 1);
  try
  {
    readEnvSetting(TEST_VAR, 3, 1, 1000000);
    CHECK(false);
  }
  catch (const std::runtime_error &e)
  {
    CHECK(std::string(e.what()) ==
          std::string(TEST_VAR) + " must be an integer between 1 and 1000000 (got 'abc')");
  }
  unsetenv(TEST_VAR);
}

int main()
{
  testParseValid();
  testParseOutOfRange();
  testParseMalformed();
  testParseOverflow();
  testReadEnvSetting();
  std::cout << checks << " checks, " << failures << " failures\n";
  return failures == 0 ? 0 : 1;
}

#ifndef ENVCONFIG_HPP
#define ENVCONFIG_HPP

#include <cstdlib>
#include <climits>
#include <stdexcept>
#include <string>
#include <sstream>

// true if text is only decimal digits (no sign, no spaces, not empty),
// fits in long long, and lies in [min,max]; stores the value in out.
inline bool parseBoundedInt(const char *text, long long min, long long max, long long &out)
{
  if (text == nullptr || *text == '\0')
    return false;
  long long value = 0;
  for (const char *p = text; *p != '\0'; ++p)
  {
    if (*p < '0' || *p > '9')
      return false;
    int digit = *p - '0';
    if (value > (LLONG_MAX - digit) / 10)
      return false; // overflow
    value = value * 10 + digit;
  }
  if (value < min || value > max)
    return false;
  out = value;
  return true;
}

// Unset variable -> def. Set but invalid -> throws std::runtime_error whose
// what() contains the name, e.g.
// "LRUCACHE_SIZE must be an integer between 1 and 1000000 (got 'abc')".
inline long long readEnvSetting(const char *name, long long def, long long min, long long max)
{
  const char *text = std::getenv(name);
  if (text == nullptr)
    return def;
  long long value = 0;
  if (!parseBoundedInt(text, min, max, value))
  {
    std::ostringstream msg;
    msg << name << " must be an integer between " << min << " and " << max
        << " (got '" << text << "')";
    throw std::runtime_error(msg.str());
  }
  return value;
}

#endif // ENVCONFIG_HPP

#include "src/cli.h"

#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

// Split cuts text at every separator.
// Example: "a,b,c" split on ',' gives {"a", "b", "c"}.
static std::vector<std::string> Split(const std::string& text,
                                      char separator) {
  std::vector<std::string> parts;
  std::string current;
  for (char letter : text) {
    if (letter == separator) {
      parts.push_back(current);
      current = "";
    } else {
      current += letter;
    }
  }
  parts.push_back(current);
  return parts;
}

// ParseInteger reads a whole number with an optional leading minus sign.
// Anything else such as "4x" or "" throws.
static int ParseInteger(const std::string& text, const std::string& key) {
  bool looks_like_number = !text.empty();
  for (size_t i = 0; i < text.size(); ++i) {
    bool is_digit = (text[i] >= '0' && text[i] <= '9');
    bool is_leading_minus = (i == 0 && text[i] == '-' && text.size() > 1);
    if (!is_digit && !is_leading_minus) {
      looks_like_number = false;
    }
  }
  if (!looks_like_number) {
    throw std::invalid_argument(key + " expects an integer, got '" + text +
                                "'");
  }
  return std::stoi(text);
}

// ParseOrder turns "attack" into "ATTACK" and "retreat" into "RETREAT".
static std::string ParseOrder(const std::string& text,
                              const std::string& key) {
  if (text == "attack") {
    return "ATTACK";
  }
  if (text == "retreat") {
    return "RETREAT";
  }
  throw std::invalid_argument(key + " must be attack or retreat, got '" +
                              text + "'");
}

// ParseYesNo turns "yes" into true and "no" into false.
static bool ParseYesNo(const std::string& text, const std::string& key) {
  if (text == "yes") {
    return true;
  }
  if (text == "no") {
    return false;
  }
  throw std::invalid_argument(key + " must be yes or no, got '" + text + "'");
}

// ParseTraitors reads a list such as "0:equivocate,3:corrupt".
// It throws on an unknown behavior or a process listed twice.
static std::map<int, std::string> ParseTraitors(const std::string& text) {
  std::map<int, std::string> traitors;
  if (text.empty()) {
    return traitors;
  }
  for (const std::string& item : Split(text, ',')) {
    std::vector<std::string> parts = Split(item, ':');
    if (parts.size() != 2) {
      throw std::invalid_argument("traitors entry '" + item +
                                  "' must look like ID:BEHAVIOR");
    }
    int id = ParseInteger(parts[0], "traitors");
    std::string behavior = parts[1];
    if (behavior != "corrupt" && behavior != "equivocate" &&
        behavior != "omit") {
      throw std::invalid_argument("unknown behavior '" + behavior +
                                  "', use corrupt, equivocate or omit");
    }
    if (traitors.count(id) > 0) {
      throw std::invalid_argument("traitors lists process " +
                                  std::to_string(id) + " twice");
    }
    traitors[id] = behavior;
  }
  return traitors;
}

// ApplySetting stores one key=value pair in the scenario.
// An unknown key throws.
static void ApplySetting(const std::string& key, const std::string& text,
                         Scenario& scenario) {
  if (key == "n") {
    scenario.n = ParseInteger(text, key);
  } else if (key == "m") {
    scenario.m = ParseInteger(text, key);
  } else if (key == "order") {
    scenario.order = ParseOrder(text, key);
  } else if (key == "commander") {
    scenario.commander = ParseInteger(text, key);
  } else if (key == "traitors") {
    scenario.traitors = ParseTraitors(text);
  } else if (key == "default") {
    scenario.default_value = ParseOrder(text, key);
  } else if (key == "tie") {
    scenario.tie_value = ParseOrder(text, key);
  } else if (key == "out") {
    scenario.trace_path = text;
  } else if (key == "allow-extra-faults") {
    scenario.allow_extra_faults = ParseYesNo(text, key);
  } else {
    throw std::invalid_argument("unknown key '" + key + "'");
  }
}

// ParseArguments reads each word as key=value.
// A word without '=' or a repeated key throws.
// The keys n, m and order are required.
Scenario ParseArguments(const std::vector<std::string>& args) {
  Scenario scenario;
  std::set<std::string> seen;
  for (const std::string& arg : args) {
    std::vector<std::string> parts = Split(arg, '=');
    if (parts.size() != 2) {
      throw std::invalid_argument("expected key=value, got '" + arg + "'");
    }
    std::string key = parts[0];
    if (seen.count(key) > 0) {
      throw std::invalid_argument(key + " is given more than once");
    }
    seen.insert(key);
    ApplySetting(key, parts[1], scenario);
  }
  std::vector<std::string> required = {"n", "m", "order"};
  for (const std::string& key : required) {
    if (seen.count(key) == 0) {
      throw std::invalid_argument("missing " + key);
    }
  }
  return scenario;
}

// kMaxSends is the largest L(n, m) a run may attempt.
static const long long kMaxSends = 10000000;

// CheckSendCap adds the closed-form terms of L(n, m) one at a time.
// It throws when the total passes kMaxSends.
static void CheckSendCap(int n, int m) {
  long long term = 1;
  long long total = 0;
  for (int k = 1; k <= m + 1; ++k) {
    term = term * (n - k);
    total = total + term;
    if (total > kMaxSends) {
      throw std::invalid_argument(
          "OM(m) would send more than 10,000,000 messages");
    }
  }
}

// ValidateScenario checks the sizes, the commander ID and the traitor IDs.
// More than m traitors is allowed only with allow-extra-faults=yes.
void ValidateScenario(const Scenario& scenario) {
  int n = scenario.n;
  int m = scenario.m;
  if (n < 2) {
    throw std::invalid_argument("n must be at least 2");
  }
  if (m < 0) {
    throw std::invalid_argument("m must be at least 0");
  }
  if (m >= n) {
    throw std::invalid_argument("m must be smaller than n");
  }
  // the deepest path has m + 1 members and someone must be left to receive
  if (m > n - 2) {
    throw std::invalid_argument(
        "OM(m) needs m <= n - 2 so every path has distinct members");
  }
  CheckSendCap(n, m);
  if (scenario.commander < 0 || scenario.commander >= n) {
    throw std::invalid_argument("commander must be between 0 and n - 1");
  }
  for (const auto& entry : scenario.traitors) {
    int id = entry.first;
    if (id < 0 || id >= n) {
      throw std::invalid_argument("traitor id " + std::to_string(id) +
                                  " is out of range");
    }
  }
  int traitor_count = scenario.traitors.size();
  if (traitor_count > m && !scenario.allow_extra_faults) {
    throw std::invalid_argument(
        "more than m traitors; add allow-extra-faults=yes to run anyway");
  }
}

// UsageText lists every key with its meaning and one example command.
std::string UsageText() {
  return "Usage: om n=N m=M order=attack|retreat [key=value ...]\n"
         "  n=N                     processes, ids 0..N-1, N >= 2\n"
         "  m=M                     OM(m) depth and fault bound, M <= N-2\n"
         "  order=V                 commander's order: attack or retreat\n"
         "  commander=ID            commander id (default 0)\n"
         "  traitors=LIST           ID:BEHAVIOR,... corrupt|equivocate|omit\n"
         "  default=V               missing-message value (default retreat)\n"
         "  tie=V                   tied-vote value (default retreat)\n"
         "  out=FILE                JSON Lines trace (default trace.jsonl)\n"
         "  allow-extra-faults=yes  allow more than M traitors\n"
         "Runs with L(n,m) above 10,000,000 sends are rejected\n"
         "Example: om n=4 m=1 order=attack traitors=3:omit\n";
}

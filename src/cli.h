#ifndef SRC_CLI_H_
#define SRC_CLI_H_

#include <string>
#include <vector>

#include "src/simulator.h"

// ParseArguments builds a Scenario from key=value words such as "n=4".
// It throws std::invalid_argument when a word cannot be read.
Scenario ParseArguments(const std::vector<std::string>& args);

// ValidateScenario checks that the settings fit together.
// It throws std::invalid_argument when they do not.
void ValidateScenario(const Scenario& scenario);

// UsageText returns the help text.
std::string UsageText();

#endif

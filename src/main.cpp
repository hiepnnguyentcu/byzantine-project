#include <exception>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "src/cli.h"
#include "src/simulator.h"
#include "src/trace.h"

// main reads the command line, runs the simulation, writes the trace file
// and prints the summary.
// Bad input prints an error and exits with status 2.
// An IC1 or IC2 failure is a valid result and still exits with status 0.
int main(int argc, char* argv[]) {
  std::vector<std::string> args;
  for (int i = 1; i < argc; ++i) {
    args.push_back(argv[i]);
  }
  if (args.empty() || args[0] == "help") {
    std::cout << UsageText();
    return 0;
  }
  try {
    Scenario scenario = ParseArguments(args);
    ValidateScenario(scenario);
    RunResult result = RunSimulation(scenario);
    std::ofstream trace_file(scenario.trace_path);
    if (!trace_file) {
      throw std::runtime_error("cannot open trace file '" +
                               scenario.trace_path + "'");
    }
    WriteTrace(scenario, result, trace_file);
    PrintSummary(scenario, result, std::cout);
  } catch (const std::exception& error) {
    std::cerr << "error: " << error.what() << "\n"
              << "run ./build/om help for usage\n";
    return 2;
  }
  return 0;
}

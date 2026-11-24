#ifndef SRC_TRACE_H_
#define SRC_TRACE_H_

#include <ostream>
#include <string>

#include "src/simulator.h"

// PathText turns a path into JSON text such as "[0,2,3]".
std::string PathText(const Path& path);

// WriteTrace writes one JSON object per line.
// The lines are the run settings, every send, every decision and the totals.
void WriteTrace(const Scenario& scenario, const RunResult& result,
                std::ostream& out);

// PrintSummary writes a short human-readable summary of the run.
void PrintSummary(const Scenario& scenario, const RunResult& result,
                  std::ostream& out);

#endif

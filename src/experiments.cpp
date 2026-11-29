#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "src/simulator.h"
#include "src/trace.h"

// Prediction holds one scenario and the outcome expected for it.
// P1 to P6 come from Table 2 of the report and C1 to C3 from Phase 4.
struct Prediction {
  std::string name; // Label from Table 2 such as "P1"
  Scenario scenario; // Settings for the run
  std::map<int, std::string> decisions; // Loyal lieutenant ID to predicted value
  int attempted = 0; // Predicted attempted sends
  int delivered = 0; // Predicted delivered sends
};

// MakePrediction starts a prediction with its label, n and m.
// The default and tie values keep the report's RETREAT rule.
static Prediction MakePrediction(const std::string& name, int n, int m) {
  Prediction prediction;
  prediction.name = name;
  prediction.scenario.n = n;
  prediction.scenario.m = m;
  prediction.scenario.trace_path = "results/traces/" + name + ".jsonl";
  return prediction;
}

// Predictions lists P1 to P6 exactly as Table 2 of the report states them.
static std::vector<Prediction> Predictions() {
  Prediction p1 = MakePrediction("P1", 4, 1);
  p1.scenario.order = "ATTACK";
  p1.decisions = {{1, "ATTACK"}, {2, "ATTACK"}, {3, "ATTACK"}};
  p1.attempted = 9;
  p1.delivered = 9;

  Prediction p2 = MakePrediction("P2", 4, 1);
  p2.scenario.order = "ATTACK";
  p2.scenario.traitors = {{3, "corrupt"}};
  p2.decisions = {{1, "ATTACK"}, {2, "ATTACK"}};
  p2.attempted = 9;
  p2.delivered = 9;

  Prediction p3 = MakePrediction("P3", 4, 1);
  p3.scenario.order = "ATTACK";
  p3.scenario.traitors = {{3, "omit"}};
  p3.decisions = {{1, "ATTACK"}, {2, "ATTACK"}};
  p3.attempted = 9;
  p3.delivered = 7;

  Prediction p4 = MakePrediction("P4", 7, 2);
  p4.scenario.order = "ATTACK";
  p4.scenario.traitors = {{5, "equivocate"}, {6, "equivocate"}};
  p4.decisions = {{1, "ATTACK"}, {2, "ATTACK"}, {3, "ATTACK"}, {4, "ATTACK"}};
  p4.attempted = 156;
  p4.delivered = 156;

  Prediction p5 = MakePrediction("P5", 3, 1);
  p5.scenario.order = "ATTACK";
  p5.scenario.traitors = {{2, "corrupt"}};
  p5.decisions = {{1, "RETREAT"}};
  p5.attempted = 4;
  p5.delivered = 4;

  Prediction p6 = MakePrediction("P6", 3, 1);
  p6.scenario.order = "RETREAT";
  p6.scenario.traitors = {{2, "omit"}};
  p6.decisions = {{1, "RETREAT"}};
  p6.attempted = 4;
  p6.delivered = 3;

  return {p1, p2, p3, p4, p5, p6};
}
// WriteTraceFile writes the run's JSON Lines trace to the scenario's trace path.
static void WriteTraceFile(const Scenario& scenario, const RunResult& result) {
  std::ofstream trace_file(scenario.trace_path);
  WriteTrace(scenario, result, trace_file);
}

// ObservedDecisions maps each loyal lieutenant ID to the value it decided.
static std::map<int, std::string> ObservedDecisions(const RunResult& result) {
  std::map<int, std::string> observed;
  for (const Decision& decision : result.decisions) {
    observed[decision.lieutenant] = decision.value;
  }
  return observed;
}

// DecisionText writes decisions in the form "1:A 2:A 3:A".
static std::string DecisionText(const std::map<int, std::string>& decisions) {
  std::string text;
  for (const auto& [id, value] : decisions) {
    // space between entries, none before the first one
    if (!text.empty()) {
      text += " ";
    }
    // first letter is enough, A for ATTACK and R for RETREAT
    text += std::to_string(id) + ":" + value.substr(0, 1);
  }
  return text;
}

// IcText shortens an IC result so it fits a LaTeX table cell.
static std::string IcText(const std::string& ic) {
  // the underscore in not_applicable would break LaTeX
  if (ic == "not_applicable") {
    return "n/a";
  }
  return ic;
}

// CheckPrediction runs one prediction and compares the observed decisions
// and message counts with the predicted ones.
// It writes one row of the prediction table and returns true when all of
// them match.
static bool CheckPrediction(const Prediction& prediction, std::ostream& table) {
  RunResult result = RunSimulation(prediction.scenario);
  WriteTraceFile(prediction.scenario, result);
  std::map<int, std::string> observed = ObservedDecisions(result);
  bool decisions_match = observed == prediction.decisions;
  bool counts_match = result.attempted_messages == prediction.attempted &&
                      result.delivered_messages == prediction.delivered;
  bool match = decisions_match && counts_match;
  std::cout << prediction.name << ": " << (match ? "match" : "MISMATCH")
            << " (attempted " << result.attempted_messages << ", delivered "
            << result.delivered_messages << ", IC1 " << result.ic1
            << ", IC2 " << result.ic2 << ")\n";
  // columns: ID, predicted and observed decisions, predicted and observed
  // sends as attempted / delivered, IC1, IC2, match
  table << prediction.name << " & " << DecisionText(prediction.decisions)
        << " & " << DecisionText(observed) << " & " << prediction.attempted
        << " / " << prediction.delivered << " & " << result.attempted_messages
        << " / " << result.delivered_messages << " & " << IcText(result.ic1)
        << " & " << IcText(result.ic2) << " & " << (match ? "yes" : "no")
        << " \\\\\n";
  return match;
}

// RunPredictions checks every prediction in the list and writes them as a
// LaTeX table.
// It returns the number of predictions that did not match.
static int RunPredictions(const std::vector<Prediction>& predictions,
                          std::ostream& table) {
  table << "\\begin{tabular}{@{} l l l c c l l l @{}}\n\\toprule\n"
        << "ID & Predicted & Observed & Predicted sends & Observed sends"
        << " & IC1 & IC2 & Match \\\\\n\\midrule\n";
  int failures = 0;
  for (const Prediction& prediction : predictions) {
    if (!CheckPrediction(prediction, table)) {
      ++failures;
    }
  }
  table << "\\bottomrule\n\\end{tabular}\n";
  return failures;
}

int main() {
  std::filesystem::create_directories("results/traces");
  std::filesystem::create_directories("analysis-report/tables");
  int failures = 0;
  std::ofstream prediction_table("analysis-report/tables/predictions.tex");
  failures += RunPredictions(Predictions(), prediction_table);
  std::cout << "Experiments finished with " << failures << " failed checks\n";
  return failures > 0 ? 1 : 0;
}

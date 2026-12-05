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

// Counterexamples lists the Phase 4 runs outside the theorem's guarantee.
// C1 and C2 break IC1. C3 runs C2 with the order flipped and succeeds.
// P5 already serves as the minimal IC2 failure.
static std::vector<Prediction> Counterexamples() {
  // smallest IC1 failure overall, f = 1 > m = 0
  Prediction c1 = MakePrediction("C1", 3, 0);
  c1.scenario.order = "ATTACK";
  c1.scenario.traitors = {{0, "equivocate"}};
  c1.scenario.allow_extra_faults = true;
  c1.decisions = {{1, "RETREAT"}, {2, "ATTACK"}};
  c1.attempted = 2;
  c1.delivered = 2;

  // smallest IC1 failure with f <= m, only n < 3m + 1 is broken
  Prediction c2 = MakePrediction("C2", 4, 2);
  c2.scenario.order = "ATTACK";
  c2.scenario.traitors = {{1, "equivocate"}};
  c2.decisions = {{2, "ATTACK"}, {3, "RETREAT"}};
  c2.attempted = 15;
  c2.delivered = 15;

  // same as C2 with order RETREAT, every tie now matches the order
  Prediction c3 = MakePrediction("C3", 4, 2);
  c3.scenario.order = "RETREAT";
  c3.scenario.traitors = {{1, "equivocate"}};
  c3.decisions = {{2, "RETREAT"}, {3, "RETREAT"}};
  c3.attempted = 15;
  c3.delivered = 15;

  return {c1, c2, c3};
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

// kMatrixConfigs lists the (n, m) pairs of the experiment matrix.
// (4, 1) and (7, 2) sit on the boundary n = 3m + 1. The rest are below it.
static const std::vector<std::pair<int, int>> kMatrixConfigs = {
    {4, 1}, {7, 2}, {3, 1}, {4, 2}, {5, 2}, {6, 2}};

// SettingsFrom lists every assignment for processes id to n - 1 that uses at
// most budget traitors. Each process is loyal, or it takes one of three
// behaviors if budget is left.
static std::vector<std::map<int, std::string>> SettingsFrom(int id, int n,
                                                            int budget) {
  // every process has a choice, so one empty setting is the complete base case
  if (id == n) {
    return {std::map<int, std::string>{}};
  }
  // process id stays loyal, so every setting below it keeps the same budget
  std::vector<std::map<int, std::string>> settings =
      SettingsFrom(id + 1, n, budget);
  // no traitor is left to place, so the loyal choice is the only one
  if (budget == 0) {
    return settings;
  }
  // process id is a traitor, so every setting below it uses one budget unit
  const std::vector<std::map<int, std::string>> rest =
      SettingsFrom(id + 1, n, budget - 1);
  // each traitor behavior gives its own copy of every setting in rest
  for (const std::string& behavior : {"corrupt", "equivocate", "omit"}) {
    for (std::map<int, std::string> traitors : rest) {
      // the copy gets process id added with this behavior
      traitors[id] = behavior;
      settings.push_back(traitors);
    }
  }
  return settings;
}

// TraitorSettings performs backtracking to list every way to pick at most m traitors among n
// processes and give each one a behavior.
// The budget starts at m, and each traitor choice spends one unit of it.
static std::vector<std::map<int, std::string>> TraitorSettings(int n, int m) {
  return SettingsFrom(0, n, m);
}

// TraitorText writes the traitors in the form "1:corrupt 3:omit".
// It writes "none" when every process is loyal.
static std::string TraitorText(const std::map<int, std::string>& traitors) {
  if (traitors.empty()) {
    return "none";
  }
  std::string text;
  // std::map keeps the IDs in ascending order
  for (const auto& [id, behavior] : traitors) {
    // space between entries, none before the first one
    if (!text.empty()) {
      text += " ";
    }
    text += std::to_string(id) + ":" + behavior;
  }
  return text;
}

// HasOmitTraitor checks whether any traitor uses the omit behavior.
static bool HasOmitTraitor(const Scenario& scenario) {
  for (const auto& [id, behavior] : scenario.traitors) {
    if (behavior == "omit") {
      return true;
    }
  }
  return false;
}

// CheckMatrixRun applies the automatic checks to one matrix run.
// It prints each failed check and returns how many failed.
static int CheckMatrixRun(const Scenario& scenario, const RunResult& result) {
  std::vector<std::string> failed; // reason for every check that failed

  // check 1: traitors still make every send, so faults never change the
  // attempted count
  if (result.attempted_messages !=
      ExpectedMessageCount(scenario.n, scenario.m)) {
    failed.push_back("attempted sends differ from L(n, m)");
  }

  // check 2: only omit drops messages, and every omit traitor drops at
  // least one
  bool dropped = result.delivered_messages < result.attempted_messages;
  if (dropped != HasOmitTraitor(scenario)) {
    failed.push_back("delivered count disagrees with omission");
  }

  // check 3: IC2 speaks only about a loyal commander
  bool commander_traitor = scenario.traitors.count(scenario.commander) > 0;
  if ((result.ic2 == "not_applicable") != commander_traitor) {
    failed.push_back("IC2 applicability disagrees with commander loyalty");
  }

  // check 4: Theorem 1 itself
  // n >= 3m + 1 and at most m traitors must give IC1 pass and IC2 pass or
  // not_applicable
  if (TheoremApplies(scenario) &&
      (result.ic1 != "pass" || result.ic2 == "fail")) {
    failed.push_back("qualifying run broke IC1 or IC2");
  }

  // print the run settings next to each failure so it can be rerun with om
  for (const std::string& reason : failed) {
    std::cout << "FAILED " << reason << ": n=" << scenario.n
              << " m=" << scenario.m << " order=" << scenario.order
              << " traitors=" << TraitorText(scenario.traitors) << "\n";
  }
  return static_cast<int>(failed.size());
}

// WriteCsvHeader writes the column names of results/runs.csv.
static void WriteCsvHeader(std::ostream& csv) {
  csv << "n,m,f,traitors,commander_traitor,order,qualifying,ic1,ic2,"
         "attempted,delivered,expected\n";
}

// WriteCsvRow writes one matrix run as a CSV row.
static void WriteCsvRow(std::ostream& csv, const Scenario& scenario,
                        const RunResult& result) {
  bool commander_traitor = scenario.traitors.count(scenario.commander) > 0;
  // columns follow the order in WriteCsvHeader
  // f is the actual traitor count of this run
  csv << scenario.n << "," << scenario.m << "," << scenario.traitors.size()
      << "," << TraitorText(scenario.traitors) << ","
      << (commander_traitor ? "yes" : "no") << "," << scenario.order << ","
      << (TheoremApplies(scenario) ? "yes" : "no") << "," << result.ic1
      << "," << result.ic2 << "," << result.attempted_messages << ","
      << result.delivered_messages << "," << result.expected_messages << "\n";
}

// MatrixGroup names one row of the matrix table.
// Its fields are n, m, the traitor count f and whether the commander is a
// traitor.
typedef std::tuple<int, int, int, bool> MatrixGroup;

// MatrixTally counts the outcomes of the runs in one matrix group.
struct MatrixTally {
  int runs = 0; // Runs in the group
  int ic1_pass = 0; // Runs where IC1 passed
  int ic2_pass = 0; // Runs where IC2 passed
  int ic2_fail = 0; // Runs where IC2 failed
  int count_match = 0; // Runs whose attempted sends equal L(n, m)
};

// AddToTally adds one matrix run to the tally of its group.
static void AddToTally(MatrixTally& tally, const Scenario& scenario,
                       const RunResult& result) {
  ++tally.runs;
  if (result.ic1 == "pass") {
    ++tally.ic1_pass;
  }
  if (result.ic2 == "pass") {
    ++tally.ic2_pass;
  }
  if (result.ic2 == "fail") {
    ++tally.ic2_fail;
  }
  if (result.attempted_messages ==
      ExpectedMessageCount(scenario.n, scenario.m)) {
    ++tally.count_match;
  }
}

// WriteMatrixTable writes one LaTeX row per matrix group.
// Rows follow the order of kMatrixConfigs, then f, then commander loyalty.
static void WriteMatrixTable(const std::map<MatrixGroup, MatrixTally>& tallies,
                             std::ostream& table) {
  table << "\\begin{tabular}{@{} r r r l r r r r r @{}}\n\\toprule\n"
        << "$n$ & $m$ & $f$ & Commander & Runs & IC1 pass & IC2 pass"
        << " & IC2 fail & $L(n,m)$ match \\\\\n";
  for (const auto& [n, m] : kMatrixConfigs) {
    // a rule before each (n, m) block
    table << "\\midrule\n";
    for (int f = 0; f <= m; ++f) {
      for (bool commander_traitor : {false, true}) {
        auto found = tallies.find({n, m, f, commander_traitor});
        // f = 0 has no traitor commander group
        if (found == tallies.end()) {
          continue;
        }
        const MatrixTally& tally = found->second;
        table << n << " & " << m << " & " << f << " & "
              << (commander_traitor ? "traitor" : "loyal") << " & "
              << tally.runs << " & " << tally.ic1_pass << " & ";
        // IC2 says nothing about a traitor commander
        if (commander_traitor) {
          table << "n/a & n/a";
        } else {
          table << tally.ic2_pass << " & " << tally.ic2_fail;
        }
        table << " & " << tally.count_match << " \\\\\n";
      }
    }
  }
  table << "\\bottomrule\n\\end{tabular}\n";
}

// RunMatrix runs every matrix scenario with commander 0.
// It checks each run, writes one CSV row per run and the summary table, and
// returns the number of failed checks.
static int RunMatrix(std::ostream& csv, std::ostream& table) {
  WriteCsvHeader(csv);
  std::map<MatrixGroup, MatrixTally> tallies; // one tally per table row
  int runs = 0; // every matrix run
  int qualifying = 0; // runs where Theorem 1 applies
  int failures = 0; // failed checks over all runs
  // 6 configs x every traitor setting x 2 orders gives 1122 runs
  for (const auto& [n, m] : kMatrixConfigs) {
    for (const auto& traitors : TraitorSettings(n, m)) {
      // commander value is the last matrix dimension
      for (const char* order : {"ATTACK", "RETREAT"}) {
        // commander, default and tie keep their Scenario defaults
        // 0, RETREAT and RETREAT
        Scenario scenario;
        scenario.n = n;
        scenario.m = m;
        scenario.order = order;
        scenario.traitors = traitors;
        RunResult result = RunSimulation(scenario);
        failures += CheckMatrixRun(scenario, result);
        WriteCsvRow(csv, scenario, result);
        bool commander_traitor = traitors.count(scenario.commander) > 0;
        int f = static_cast<int>(traitors.size());
        AddToTally(tallies[{n, m, f, commander_traitor}], scenario, result);
        ++runs;
        if (TheoremApplies(scenario)) {
          ++qualifying;
        }
      }
    }
  }
  WriteMatrixTable(tallies, table);
  std::cout << "Matrix: " << runs << " runs, " << qualifying
            << " qualifying\n";
  return failures;
}

// kCostSizes lists the n values of the cost-growth runs.
static const std::vector<int> kCostSizes = {4, 7, 10, 13};

// kCostMaxDepth is the largest m of the cost-growth runs.
static const int kCostMaxDepth = 4;

// RunCostGrowth runs one fault-free scenario for every n in kCostSizes and
// every m from 0 to kCostMaxDepth that n allows.
// It writes the attempted sends as a LaTeX table and returns the number of
// runs whose count differs from L(n, m).
static int RunCostGrowth(std::ostream& table) {
  table << "\\begin{tabular}{@{} r r r r r r @{}}\n\\toprule\n"
        << "$n$ & $m=0$ & $m=1$ & $m=2$ & $m=3$ & $m=4$ \\\\\n\\midrule\n";
  int runs = 0;
  int failures = 0;
  for (int n : kCostSizes) {
    table << n;
    for (int m = 0; m <= kCostMaxDepth; ++m) {
      // OM(m) needs m + 2 distinct processes on its longest path
      if (m > n - 2) {
        table << " & --";
        continue;
      }
      // commander 0 orders ATTACK and every process stays loyal
      Scenario scenario;
      scenario.n = n;
      scenario.m = m;
      RunResult result = RunSimulation(scenario);
      ++runs;
      if (result.attempted_messages != ExpectedMessageCount(n, m)) {
        std::cout << "FAILED cost growth: n=" << n << " m=" << m
                  << " attempted " << result.attempted_messages << "\n";
        ++failures;
      }
      // bold marks the boundary n = 3m + 1
      if (n == 3 * m + 1) {
        table << " & \\textbf{" << result.attempted_messages << "}";
      } else {
        table << " & " << result.attempted_messages;
      }
    }
    table << " \\\\\n";
  }
  table << "\\bottomrule\n\\end{tabular}\n";
  std::cout << "Cost growth: " << runs << " runs\n";
  return failures;
}

// main runs every experiment and writes the results.
// It exits with status 1 when any check fails.
int main() {
  std::filesystem::create_directories("results/traces");
  std::filesystem::create_directories("analysis-report/tables");
  int failures = 0; // failed checks over every experiment

  // part 1: P1 to P6 from Table 2 of the report
  std::ofstream prediction_table("analysis-report/tables/predictions.tex");
  failures += RunPredictions(Predictions(), prediction_table);

  // part 2: the full experiment matrix/ one CSV row per run
  std::ofstream csv("results/runs.csv");
  std::ofstream matrix_table("analysis-report/tables/matrix.tex");
  failures += RunMatrix(csv, matrix_table);

  // part 3: fault-free cost growth over n and m
  std::ofstream cost_table("analysis-report/tables/cost.tex");
  failures += RunCostGrowth(cost_table);

  // part 4: Phase 4 counterexamples and the below-threshold success
  std::ofstream counterexample_table(
      "analysis-report/tables/counterexamples.tex");
  failures += RunPredictions(Counterexamples(), counterexample_table);
  std::cout << "Experiments finished with " << failures << " failed checks\n";
  if (failures > 0) {
    return 1;
  }
  return 0;
}

#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "src/cli.h"
#include "src/simulator.h"
#include "src/trace.h"

// failure_count counts the checks that failed in this test run.
static int failure_count = 0;

// Check prints PASS or FAIL with the test name.
// A failed check adds one to failure_count.
static void Check(bool condition, const std::string& name) {
  if (condition) {
    std::cout << "PASS " << name << "\n";
  } else {
    std::cout << "FAIL " << name << "\n";
    ++failure_count;
  }
}

// MakeScenario builds a fault-free scenario from n, m and the order.
// Every other setting keeps its default value.
static Scenario MakeScenario(int n, int m, const std::string& order) {
  Scenario scenario;
  scenario.n = n;
  scenario.m = m;
  scenario.order = order;
  return scenario;
}

// AllDecide checks that every lieutenant decided the given value.
// A run with no decisions fails the check.
static bool AllDecide(const RunResult& result, const std::string& value) {
  if (result.decisions.empty()) {
    return false;
  }
  for (const Decision& decision : result.decisions) {
    if (decision.value != value) {
      return false;
    }
  }
  return true;
}

// DecisionOf returns the value one lieutenant decided.
// It returns "none" when that lieutenant has no decision.
static std::string DecisionOf(const RunResult& result, int lieutenant) {
  for (const Decision& decision : result.decisions) {
    if (decision.lieutenant == lieutenant) {
      return decision.value;
    }
  }
  return "none";
}

// VotesOf turns a list of values into votes from processes 0, 1, 2 and so on.
static std::vector<Vote> VotesOf(const std::vector<std::string>& values) {
  std::vector<Vote> votes;
  for (size_t i = 0; i < values.size(); ++i) {
    Vote vote;
    vote.from = i;
    vote.value = values[i];
    votes.push_back(vote);
  }
  return votes;
}

// TestMajorityAndTie checks a clear ATTACK win and a clear RETREAT win.
// It also checks that a tie returns the tie value and one vote wins alone.
static void TestMajorityAndTie() {
  Check(Majority(VotesOf({"ATTACK", "ATTACK", "RETREAT"}), "RETREAT") ==
            "ATTACK",
        "majority A,A,R is ATTACK");
  Check(Majority(VotesOf({"RETREAT", "RETREAT", "ATTACK"}), "ATTACK") ==
            "RETREAT",
        "majority R,R,A is RETREAT");
  Check(Majority(VotesOf({"ATTACK", "RETREAT"}), "RETREAT") == "RETREAT",
        "tie uses tie value RETREAT");
  Check(Majority(VotesOf({"ATTACK", "RETREAT"}), "ATTACK") == "ATTACK",
        "tie uses tie value ATTACK");
  Check(Majority(VotesOf({"ATTACK"}), "RETREAT") == "ATTACK",
        "single vote wins");
}

// CheckFaultFree runs one scenario with no traitors.
// Every lieutenant must decide the commander's order.
// The number of sends must match L(n, m) and every message is delivered.
// IC1 and IC2 must both pass.
static void CheckFaultFree(int n, int m, const std::string& order) {
  RunResult result = RunSimulation(MakeScenario(n, m, order));
  bool ok = AllDecide(result, order) &&
            result.attempted_messages == result.expected_messages &&
            result.delivered_messages == result.attempted_messages &&
            result.ic1 == "pass" && result.ic2 == "pass";
  Check(ok, "fault-free n=" + std::to_string(n) + " m=" + std::to_string(m) +
                " " + order);
}

// TestFaultFree covers the base case OM(0) and the recursive cases OM(1)
// and OM(2) with both orders.
static void TestFaultFree() {
  CheckFaultFree(4, 0, "ATTACK");
  CheckFaultFree(4, 0, "RETREAT");
  CheckFaultFree(4, 1, "ATTACK");
  CheckFaultFree(4, 1, "RETREAT");
  CheckFaultFree(4, 2, "ATTACK");
  CheckFaultFree(7, 2, "RETREAT");
}

// ClosedForm adds the terms (n - 1) + (n - 1)(n - 2) + ... with m + 1 terms.
static int ClosedForm(int n, int m) {
  int total = 0;
  int term = 1;
  for (int k = 1; k <= m + 1; ++k) {
    term = term * (n - k);
    total = total + term;
  }
  return total;
}

// TestRecurrence checks L(n, m) against the table in the Phase 1 report.
// It then checks that every run sends exactly L(n, m) messages.
// The closed form must agree for every n from 2 to 8.
static void TestRecurrence() {
  Check(ExpectedMessageCount(4, 0) == 3 && ExpectedMessageCount(4, 1) == 9 &&
            ExpectedMessageCount(4, 2) == 15 &&
            ExpectedMessageCount(7, 1) == 36 &&
            ExpectedMessageCount(7, 2) == 156 &&
            ExpectedMessageCount(10, 3) == 3609,
        "L(n,m) matches report table");
  bool all_match = true;
  for (int n = 2; n <= 8; ++n) {
    for (int m = 0; m <= n - 2; ++m) {
      RunResult result = RunSimulation(MakeScenario(n, m, "ATTACK"));
      int expected = ExpectedMessageCount(n, m);
      if (result.attempted_messages != expected ||
          ClosedForm(n, m) != expected) {
        all_match = false;
      }
    }
  }
  Check(all_match, "attempted messages equal recurrence and closed form");
}

// TestPredictions checks P1 to P6 from the Phase 1 report.
static void TestPredictions() {
  RunResult p1 = RunSimulation(MakeScenario(4, 1, "ATTACK"));
  Check(AllDecide(p1, "ATTACK") && p1.attempted_messages == 9 &&
            p1.delivered_messages == 9,
        "P1 fault-free");

  Scenario s2 = MakeScenario(4, 1, "ATTACK");
  s2.traitors[3] = "corrupt";
  RunResult p2 = RunSimulation(s2);
  Check(AllDecide(p2, "ATTACK") && p2.attempted_messages == 9 &&
            p2.delivered_messages == 9,
        "P2 traitor 3 corrupts");

  Scenario s3 = MakeScenario(4, 1, "ATTACK");
  s3.traitors[3] = "omit";
  RunResult p3 = RunSimulation(s3);
  Check(AllDecide(p3, "ATTACK") && p3.attempted_messages == 9 &&
            p3.delivered_messages == 7,
        "P3 traitor 3 omits");

  Scenario s4 = MakeScenario(7, 2, "ATTACK");
  s4.traitors[5] = "equivocate";
  s4.traitors[6] = "equivocate";
  RunResult p4 = RunSimulation(s4);
  Check(AllDecide(p4, "ATTACK") && p4.decisions.size() == 4 &&
            p4.attempted_messages == 156 && p4.delivered_messages == 156,
        "P4 traitors 5 and 6 equivocate");

  Scenario s5 = MakeScenario(3, 1, "ATTACK");
  s5.traitors[2] = "corrupt";
  RunResult p5 = RunSimulation(s5);
  Check(DecisionOf(p5, 1) == "RETREAT" && p5.ic2 == "fail" &&
            p5.attempted_messages == 4,
        "P5 below threshold violates IC2");

  Scenario s6 = MakeScenario(3, 1, "RETREAT");
  s6.traitors[2] = "corrupt";
  RunResult p6 = RunSimulation(s6);
  Check(DecisionOf(p6, 1) == "RETREAT" && p6.ic2 == "pass" &&
            p6.attempted_messages == 4,
        "P6 below threshold still satisfies IC2");
}

// TestTraitorCommander gives the commander each traitor behavior.
// The lieutenants must still agree and IC2 does not apply.
static void TestTraitorCommander() {
  std::vector<std::string> behaviors = {"corrupt", "equivocate", "omit"};
  for (const std::string& behavior : behaviors) {
    Scenario scenario = MakeScenario(4, 1, "ATTACK");
    scenario.traitors[0] = behavior;
    RunResult result = RunSimulation(scenario);
    Check(result.ic1 == "pass" && result.ic2 == "not_applicable",
          "traitor commander " + behavior + " keeps IC1 with IC2 n/a");
  }
}

// TestConfiguredDefaultAndTie sets the default and the tie value to ATTACK.
// Each setting must change the decision on its own.
static void TestConfiguredDefaultAndTie() {
  Scenario silent = MakeScenario(3, 0, "RETREAT");
  silent.traitors[0] = "omit";
  silent.default_value = "ATTACK";
  Check(AllDecide(RunSimulation(silent), "ATTACK"),
        "omitted commander gives configured default");

  Scenario tie = MakeScenario(3, 1, "ATTACK");
  tie.traitors[2] = "corrupt";
  tie.tie_value = "ATTACK";
  Check(DecisionOf(RunSimulation(tie), 1) == "ATTACK",
        "configured tie value ATTACK is used");
}

// InputsAreOwnMessages checks every vote against the send log.
// At m = 1 each sender sends each receiver exactly one message.
// A vote must equal the message addressed to that lieutenant.
// An omitted message must show up as the default value.
static bool InputsAreOwnMessages(const Scenario& scenario) {
  RunResult result = RunSimulation(scenario);
  for (const Decision& decision : result.decisions) {
    for (const Vote& vote : decision.inputs) {
      bool found = false;
      for (const SendRecord& record : result.sends) {
        bool same_pair = record.sender == vote.from &&
                         record.receiver == decision.lieutenant;
        if (!same_pair) {
          continue;
        }
        std::string used = record.delivered;
        if (record.omitted) {
          used = scenario.default_value;
        }
        found = (used == vote.value);
      }
      if (!found) {
        return false;
      }
    }
  }
  return true;
}

// TestInputsAreOwnMessages checks local knowledge for P2 and P3.
static void TestInputsAreOwnMessages() {
  Scenario corrupt = MakeScenario(4, 1, "ATTACK");
  corrupt.traitors[3] = "corrupt";
  Check(InputsAreOwnMessages(corrupt), "P2 votes are own messages");

  Scenario omit = MakeScenario(4, 1, "ATTACK");
  omit.traitors[3] = "omit";
  Check(InputsAreOwnMessages(omit), "P3 votes are own messages or default");
}

// HasRepeatedId checks whether a path lists any process twice.
static bool HasRepeatedId(const Path& path) {
  std::set<int> ids;
  for (int id : path) {
    if (ids.count(id) > 0) {
      return true;
    }
    ids.insert(id);
  }
  return false;
}

// TestPathsAndDepth checks every send of an n = 6, m = 3 run.
// No path repeats a process and no message is sent twice.
// Depth plus path length always equals m + 1.
// Sequence numbers run 1, 2, 3 and so on with no gaps.
static void TestPathsAndDepth() {
  Scenario scenario = MakeScenario(6, 3, "ATTACK");
  scenario.traitors[2] = "omit";
  RunResult result = RunSimulation(scenario);
  std::set<Path> seen_messages;
  bool all_good = true;
  int expected_seq = 1;
  for (const SendRecord& record : result.sends) {
    Path message = record.path;
    message.push_back(record.receiver);
    int length = record.path.size();
    if (HasRepeatedId(message) || length + record.depth != scenario.m + 1 ||
        seen_messages.count(message) > 0 || record.seq != expected_seq) {
      all_good = false;
    }
    seen_messages.insert(message);
    ++expected_seq;
  }
  Check(all_good, "paths distinct, depth agrees, no repeats, seq in order");
  Check(result.attempted_messages == ExpectedMessageCount(6, 3),
        "omission keeps attempted messages = L(6,3)");
}

// BoundaryScenarios lists every placement of one traitor with every behavior
// and both orders. When m >= 2 it also lists every pair of traitors.
static std::vector<Scenario> BoundaryScenarios(int n, int m) {
  std::vector<std::string> behaviors = {"corrupt", "equivocate", "omit"};
  std::vector<std::string> orders = {"ATTACK", "RETREAT"};
  std::vector<Scenario> scenarios;
  for (const std::string& order : orders) {
    for (int first = 0; first < n; ++first) {
      for (const std::string& first_behavior : behaviors) {
        Scenario one = MakeScenario(n, m, order);
        one.traitors[first] = first_behavior;
        scenarios.push_back(one);
        if (m < 2) {
          continue;
        }
        for (int second = first + 1; second < n; ++second) {
          for (const std::string& second_behavior : behaviors) {
            Scenario two = one;
            two.traitors[second] = second_behavior;
            scenarios.push_back(two);
          }
        }
      }
    }
  }
  return scenarios;
}

// TestTheoremAtBoundary runs every boundary scenario at n = 3m + 1.
// IC1 must pass and IC2 must never fail.
static void TestTheoremAtBoundary(int n, int m) {
  std::vector<Scenario> scenarios = BoundaryScenarios(n, m);
  int violations = 0;
  for (const Scenario& scenario : scenarios) {
    RunResult result = RunSimulation(scenario);
    if (result.ic1 != "pass" || result.ic2 == "fail") {
      ++violations;
    }
  }
  Check(violations == 0, "IC1 and IC2 hold in all " +
                             std::to_string(scenarios.size()) +
                             " runs at n=" + std::to_string(n) +
                             " m=" + std::to_string(m));
}

// TestDeterminism runs the same scenario twice and writes both traces.
// The two traces must be identical byte for byte.
static void TestDeterminism() {
  Scenario scenario = MakeScenario(7, 2, "ATTACK");
  scenario.traitors[5] = "equivocate";
  scenario.traitors[6] = "equivocate";
  std::ostringstream first;
  std::ostringstream second;
  WriteTrace(scenario, RunSimulation(scenario), first);
  WriteTrace(scenario, RunSimulation(scenario), second);
  Check(!first.str().empty() && first.str() == second.str(),
        "two identical runs give identical traces");
}

// Rejects checks that parsing or validating the words throws.
static bool Rejects(const std::vector<std::string>& args) {
  try {
    ValidateScenario(ParseArguments(args));
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

// ArgsWith returns "n=4 m=1 order=attack" followed by the extra words.
static std::vector<std::string> ArgsWith(
    const std::vector<std::string>& extra) {
  std::vector<std::string> args = {"n=4", "m=1", "order=attack"};
  for (const std::string& arg : extra) {
    args.push_back(arg);
  }
  return args;
}

// TestRejectedInputs feeds one bad command line per check.
// Every one of them must throw.
static void TestRejectedInputs() {
  Check(Rejects({"n=1", "m=0", "order=attack"}), "reject n < 2");
  Check(Rejects({"n=4", "m=-1", "order=attack"}), "reject m < 0");
  Check(Rejects({"n=3", "m=3", "order=attack"}), "reject m >= n");
  Check(Rejects({"n=3", "m=2", "order=attack"}), "reject m > n - 2");
  Check(Rejects(ArgsWith({"commander=4"})), "reject commander out of range");
  Check(Rejects({"n=4", "m=1", "order=charge"}), "reject bad order");
  Check(Rejects(ArgsWith({"traitors=1:lie"})), "reject bad behavior");
  Check(Rejects(ArgsWith({"traitors=1:omit,1:corrupt"})),
        "reject duplicate traitor id");
  Check(Rejects(ArgsWith({"traitors=9:omit"})), "reject traitor out of range");
  Check(Rejects(ArgsWith({"traitors=1:omit,2:omit"})),
        "reject more than m traitors");
  Check(Rejects({"n=4x", "m=1", "order=attack"}), "reject non-integer n");
  Check(Rejects(ArgsWith({"bogus=1"})), "reject unknown key");
  Check(Rejects(ArgsWith({"traitors"})), "reject word without '='");
  Check(Rejects(ArgsWith({"n=5"})), "reject repeated key");
  Check(Rejects({"n=4", "m=1"}), "reject missing order");
  Check(Rejects(ArgsWith({"allow-extra-faults=maybe"})),
        "reject allow-extra-faults not yes or no");
}

// TestAcceptedInputs checks the smallest valid run and the exploratory flag.
static void TestAcceptedInputs() {
  Check(!Rejects({"n=2", "m=0", "order=retreat"}), "accept n=2 m=0");
  Check(!Rejects(ArgsWith({"traitors=1:omit,2:omit",
                           "allow-extra-faults=yes"})),
        "accept extra traitors when allowed");
  Check(RunSimulation(MakeScenario(2, 0, "ATTACK")).attempted_messages == 1,
        "n=2 m=0 sends 1 message");
  Scenario parsed = ParseArguments(
      {"n=7", "m=2", "order=retreat", "commander=3", "traitors=0:omit",
       "default=attack", "tie=attack", "out=x.jsonl"});
  Check(parsed.n == 7 && parsed.m == 2 && parsed.order == "RETREAT" &&
            parsed.commander == 3 && parsed.traitors[0] == "omit" &&
            parsed.default_value == "ATTACK" && parsed.tie_value == "ATTACK" &&
            parsed.trace_path == "x.jsonl",
        "every key lands in the right field");
}

// main runs every test and returns 1 when any check failed.
int main() {
  TestMajorityAndTie();
  TestFaultFree();
  TestRecurrence();
  TestPredictions();
  TestTraitorCommander();
  TestConfiguredDefaultAndTie();
  TestInputsAreOwnMessages();
  TestPathsAndDepth();
  TestTheoremAtBoundary(4, 1);
  TestTheoremAtBoundary(7, 2);
  TestDeterminism();
  TestRejectedInputs();
  TestAcceptedInputs();
  if (failure_count == 0) {
    std::cout << "ALL TESTS PASSED\n";
    return 0;
  }
  std::cout << failure_count << " TESTS FAILED\n";
  return 1;
}

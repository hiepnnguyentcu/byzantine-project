#include <iostream>
#include <string>
#include <vector>

#include "src/simulator.h"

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
static void CheckFaultFree(int n, int m, const std::string& order) {
  RunResult result = RunSimulation(MakeScenario(n, m, order));
  Check(AllDecide(result, order), "fault-free n=" + std::to_string(n) +
                                      " m=" + std::to_string(m) + " " +
                                      order);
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

// main runs every test and returns 1 when any check failed.
int main() {
  TestMajorityAndTie();
  TestFaultFree();
  if (failure_count == 0) {
    std::cout << "ALL TESTS PASSED\n";
    return 0;
  }
  std::cout << failure_count << " TESTS FAILED\n";
  return 1;
}

#include "src/simulator.h"

#include <map>
#include <string>
#include <vector>

// TheoremApplies compares n with 3m + 1 and the traitor count with m.
// It only labels the run and proves nothing.
// When it returns true the OM(m) theorem says IC1 and IC2 must hold.
// When it returns false IC1 or IC2 may break.
bool TheoremApplies(const Scenario& scenario) {
  int traitor_count = scenario.traitors.size();
  // OM(m) needs more than three times as many processes as traitors
  bool enough_processes = scenario.n >= 3 * scenario.m + 1;
  // m is the most traitors the run is built to survive
  bool few_traitors = traitor_count <= scenario.m;
  return enough_processes && few_traitors;
}

// ExpectedMessageCount follows the recurrence down to the base case m = 0.
// m = 0 -> L(n, 0) = n - 1
// m > 0 -> L(n, m) = (n - 1) + (n - 1) * L(n - 1, m - 1)
int ExpectedMessageCount(int n, int m) {
  if (m == 0) {
    return n - 1;
  }
  return (n - 1) + (n - 1) * ExpectedMessageCount(n - 1, m - 1);
}

// Majority counts the ATTACK and RETREAT votes and returns the larger side.
// Any value other than ATTACK counts as RETREAT.
std::string Majority(const std::vector<Vote>& votes,
                     const std::string& tie_value) {
  int attack_count = 0;
  int retreat_count = 0;
  for (const Vote& vote : votes) {
    if (vote.value == "ATTACK") {
      ++attack_count;
    } else {
      ++retreat_count;
    }
  }
  if (attack_count > retreat_count) {
    return "ATTACK";
  }
  if (retreat_count > attack_count) {
    return "RETREAT";
  }
  return tie_value;
}

// IsOnPath checks whether a process ID is already on the path.
static bool IsOnPath(const Path& path, int id) {
  for (int member : path) {
    if (member == id) {
      return true;
    }
  }
  return false;
}

// IdsNotOnPath returns every process ID from 0 to n - 1 that is not on
// the path. These processes are the receivers of the next send.
static std::vector<int> IdsNotOnPath(const Path& path, int n) {
  std::vector<int> ids;
  for (int id = 0; id < n; ++id) {
    if (!IsOnPath(path, id)) {
      ids.push_back(id);
    }
  }
  return ids;
}

// ExtendPath returns a copy of the path with one more process ID added at the end.
static Path ExtendPath(const Path& path, int id) {
  Path longer = path;
  longer.push_back(id);
  return longer;
}

// IsTraitor checks whether a process ID is in the traitor list.
static bool IsTraitor(const Scenario& scenario, int id) {
  return scenario.traitors.count(id) > 0;
}

// ApplyBehavior returns what a traitor sends instead of the honest value.
// An omitting traitor sends nothing and gets an empty string back.
static std::string ApplyBehavior(const std::string& behavior,
                                 const std::string& honest_value,
                                 int receiver) {
  if (behavior == "corrupt") {
    if (honest_value == "ATTACK") {
      return "RETREAT";
    }
    return "ATTACK";
  }
  if (behavior == "equivocate") {
    if (receiver % 2 == 0) {
      return "ATTACK";
    }
    return "RETREAT";
  }
  return "";
}

// CheckIc1 passes when every loyal lieutenant decided the same value.
// Run only creates decisions for loyal lieutenants.
static std::string CheckIc1(const std::vector<Decision>& decisions) {
  for (const Decision& decision : decisions) {
    if (decision.value != decisions[0].value) {
      return "fail";
    }
  }
  return "pass";
}

// CheckIc2 passes when every loyal lieutenant follows a loyal commander.
// A traitor commander makes IC2 not applicable.
static std::string CheckIc2(const Scenario& scenario,
                            const std::vector<Decision>& decisions) {
  if (IsTraitor(scenario, scenario.commander)) {
    return "not_applicable";
  }
  for (const Decision& decision : decisions) {
    if (decision.value != scenario.order) {
      return "fail";
    }
  }
  return "pass";
}

// Simulation runs one scenario and keeps the send logs.
// All levels of the recursion write to the same log.
class Simulation {
 public:
  explicit Simulation(const Scenario& scenario) : scenario_(scenario) {}
  RunResult Run();

 private:
  std::string Send(const Path& path, int receiver, const std::string& value);
  std::map<int, std::vector<Vote>> OralMessages(const Path& path,
                                                const std::string& value);

  Scenario scenario_; // copy of input setting
  std::vector<SendRecord> sends_; // message log
};

// Send passes a value from the last process on the path to the receiver.
// It writes one record to the send log.
// It returns the value the receiver gets.
// This is the only place where a traitor changes or drops a value.
// An omitted message gives the receiver the default value.
std::string Simulation::Send(const Path& path, int receiver,
                             const std::string& value) {
  SendRecord record;
  record.seq = sends_.size() + 1;
  record.round = path.size();
  record.depth = scenario_.m + 1 - record.round;
  record.path = path;
  record.sender = path.back();
  record.receiver = receiver;
  record.action = "honest";
  record.delivered = value;
  if (IsTraitor(scenario_, record.sender)) {
    std::string behavior = scenario_.traitors[record.sender];
    record.action = behavior;
    record.delivered = ApplyBehavior(behavior, value, receiver);
    record.omitted = (behavior == "omit");
  }
  sends_.push_back(record);
  if (record.omitted) {
    return scenario_.default_value; // defaults to default_value
  }
  return record.delivered;
}

// OralMessages runs one OM instance led by the last process on the path.
// It returns the votes of every receiver.
// The first vote is the value the receiver got directly.
// Each later vote is the majority result of a sub-instance led by
// another receiver.
//
// Dry run with n = 4, m = 1, commander 0 and order ATTACK (A):
//   OralMessages([0], A)
//     0 sends A to 1, 2 and 3
//     votes = {1: [0:A], 2: [0:A], 3: [0:A]}
//     path length 1 < m + 1 = 2 -> each receiver relays
//     relayer 1: OralMessages([0,1], A)
//       1 sends A to 2 and 3
//       path length 2 == m + 1 -> base case returns {2: [1:A], 3: [1:A]}
//       votes[2] gets 1:Majority([A]) = 1:A
//       votes[3] gets 1:Majority([A]) = 1:A
//     relayer 2: OralMessages([0,2], A) -> votes[1] and votes[3] get 2:A
//     relayer 3: OralMessages([0,3], A) -> votes[1] and votes[2] get 3:A
//     returns {1: [0:A, 2:A, 3:A],
//              2: [0:A, 1:A, 3:A],
//              3: [0:A, 1:A, 2:A]}
//   9 sends in total, which matches L(4, 1) = 9

std::map<int, std::vector<Vote>> Simulation::OralMessages(
    const Path& path, const std::string& value) {
  
  // current commander sends a message to every other process
  // receivers are the processes not on the path yet
  std::vector<int> receivers = IdsNotOnPath(path, scenario_.n);
  // votes maps each receiver to the list of votes it collects
  std::map<int, std::vector<Vote>> votes;
  for (int receiver : receivers) {
    Vote received;
    received.from = path.back(); // sender of this instance
    received.value = Send(path, receiver, value); // what the receiver gets
    votes[receiver].push_back(received); // direct value is always vote 0
  }

  // base case m = 0: stop and keep direct values
  int level = path.size(); // number of processes on the path
  if (level == scenario_.m + 1) {
    return votes;
  }

  // each process relays the message via recursion
  for (int relayer : receivers) {
    // votes[relayer][0] is the message value the relayer got directly from path.back()
    std::string value_to_relay = votes[relayer][0].value;
    // the relayer becomes the sender of a smaller OM instance
    std::map<int, std::vector<Vote>> sub_votes =
        OralMessages(ExtendPath(path, relayer), value_to_relay);
    // skip self
    for (int other_receiver : receivers) {
      if (other_receiver == relayer) {
        continue;
      }
      // squash what other_receiver heard in the sub-instance into one vote
      Vote result;
      result.from = relayer; // the vote is about the relayer's value
      result.value = Majority(sub_votes[other_receiver], scenario_.tie_value);
      votes[other_receiver].push_back(result);
    }
  }
  return votes;
}

// Run starts OM(m) from the commander and builds one decision per loyal
// lieutenant. Each decision is the majority of that lieutenant's votes.
// It then counts the messages and checks IC1 and IC2.
RunResult Simulation::Run() {
  Path start;
  start.push_back(scenario_.commander);
  std::map<int, std::vector<Vote>> votes = OralMessages(start, scenario_.order);

  RunResult result;
  for (int id = 0; id < scenario_.n; ++id) {
    // only loyal lieutenants get a decision
    // the commander and the traitors are skipped
    if (id == scenario_.commander || IsTraitor(scenario_, id)) {
      continue;
    }
    Decision decision;
    decision.lieutenant = id;
    decision.inputs = votes[id];
    decision.value = Majority(votes[id], scenario_.tie_value);
    result.decisions.push_back(decision);
  }
  result.sends = sends_;
  result.attempted_messages = sends_.size();
  result.expected_messages = ExpectedMessageCount(scenario_.n, scenario_.m);
  for (const SendRecord& record : sends_) {
    if (!record.omitted) {
      ++result.delivered_messages;
    }
  }
  result.ic1 = CheckIc1(result.decisions);
  result.ic2 = CheckIc2(scenario_, result.decisions);
  return result;
}

// RunSimulation creates a new Simulation so every run starts with an
// empty send log.
RunResult RunSimulation(const Scenario& scenario) {
  Simulation simulation(scenario);
  return simulation.Run();
}

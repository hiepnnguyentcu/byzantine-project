#include "src/simulator.h"

#include <map>
#include <string>
#include <vector>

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

  Scenario scenario_;
  std::vector<SendRecord> sends_;
};

// Send passes a value from the last process on the path to the receiver.
// It writes one record to the send log.
// It returns the value the receiver gets.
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
  sends_.push_back(record);
  return record.delivered;
}

// OralMessages runs one OM instance led by the last process on the path.
// It returns the votes of every receiver.
// The first vote is the value the receiver got directly.
// Each later vote is the majority result of a sub-instance led by
// another receiver.
std::map<int, std::vector<Vote>> Simulation::OralMessages(
    const Path& path, const std::string& value) {
  std::vector<int> receivers = IdsNotOnPath(path, scenario_.n);
  std::map<int, std::vector<Vote>> votes;
  for (int receiver : receivers) {
    Vote received;
    received.from = path.back();
    received.value = Send(path, receiver, value);
    votes[receiver].push_back(received);
  }

  int level = path.size();
  if (level == scenario_.m + 1) {
    return votes;
  }

  for (int leader : receivers) {
    std::string leader_value = votes[leader][0].value;
    std::map<int, std::vector<Vote>> sub_votes =
        OralMessages(ExtendPath(path, leader), leader_value);
    for (int receiver : receivers) {
      if (receiver == leader) {
        continue;
      }
      Vote result;
      result.from = leader;
      result.value = Majority(sub_votes[receiver], scenario_.tie_value);
      votes[receiver].push_back(result);
    }
  }
  return votes;
}

// Run starts OM(m) from the commander and builds one decision per
// lieutenant. Each decision is the majority of that lieutenant's votes.
RunResult Simulation::Run() {
  Path start;
  start.push_back(scenario_.commander);
  std::map<int, std::vector<Vote>> votes = OralMessages(start, scenario_.order);

  RunResult result;
  for (int id = 0; id < scenario_.n; ++id) {
    if (id == scenario_.commander) {
      continue;
    }
    Decision decision;
    decision.lieutenant = id;
    decision.inputs = votes[id];
    decision.value = Majority(votes[id], scenario_.tie_value);
    result.decisions.push_back(decision);
  }
  result.sends = sends_;
  return result;
}

// RunSimulation creates a new Simulation so every run starts with an
// empty send log.
RunResult RunSimulation(const Scenario& scenario) {
  Simulation simulation(scenario);
  return simulation.Run();
}

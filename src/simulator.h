#ifndef SRC_SIMULATOR_H_
#define SRC_SIMULATOR_H_

#include <map>
#include <string>
#include <vector>

// A path includes the process IDs that the current message has been passed.
// Last ID is the current sender.
typedef std::vector<int> Path;

// A scenario defines the current simulation configuration.
struct Scenario {
  int n = 0; // Total number of processes
  int m = 0; // Recursion depth/ maximum number of Byzantine processes
  int commander = 0; // Initial commander process ID
  std::string order = "ATTACK"; // Initial order from comander
  std::string tie_value = "RETREAT"; // Tie-breaking value for majority function
  std::string default_value = "RETREAT"; // Value used for an omitted message
  std::map<int, std::string> traitors; // Traitor process ID to its behavior
  std::string trace_path = "trace.jsonl"; // File for the JSON Lines trace
  bool allow_extra_faults = false; // Allow more than m traitors
};

// A vote records the process ID casting the vote and the vote's value.
struct Vote {
  int from = 0; // Process ID
  std::string value; // Vote value (ATTACK/ RETREAT)
};

// SendRecord defines the send trace recorded when a message is sent.
struct SendRecord {
  int seq = 0; // Message sent order from a sender
  int round = 0; // Current recursion level, equal to the path length
  int depth = 0; // Recursion levels left, m + 1 - round
  Path path; // Relay chain from the commander by process ID(s), ends with the sender
  int sender = 0; // Sender's process ID
  int receiver = 0; // Receiver's process ID
  // Categorize process behavior (includes: "honest", "corrupt", "equivocate", "omit")
  // "honest": relays the exact message
  // "corrupt": relays an opposite command ("ATTACK" to "RETREAT" and vice versa)
  // "equivocate": drop the message
  std::string action; 
  std::string delivered; // Value of the delivered message
  bool omitted = false; // True when the sender sent nothing
};

// Decision defines the final decision from a process based on 
// the majority vote recorded in inputs.
struct Decision {
  int lieutenant = 0;
  std::string value;
  std::vector<Vote> inputs;
};

// A run result includes send records and decisions from all processes
struct RunResult {
  std::vector<SendRecord> sends; // Every message from the run
  std::vector<Decision> decisions; // Decision from each loyal lieutenant
  int attempted_messages = 0; // Number of messages in the log
  int expected_messages = 0; // Message count L(n, m) from the recurrence
  int delivered_messages = 0; // Number of messages that were not omitted
  std::string ic1; // "pass" or "fail"
  std::string ic2; // "pass", "fail" or "not_applicable"
};

// TheoremApplies checks the conditions of the OM(m) theorem.
// It needs n >= 3m + 1 and at most m traitors.
bool TheoremApplies(const Scenario& scenario);

// ExpectedMessageCount returns L(n, m), the number of sends OM(m) makes.
// L(n, 0) = n - 1 and L(n, m) = (n - 1) + (n - 1) * L(n - 1, m - 1).
int ExpectedMessageCount(int n, int m);

// Function for counting and return the majority vote.
// A tie returns tie_value.
std::string Majority(const std::vector<Vote>& votes,
                     const std::string& tie_value);

// Public entry function that receives a configuration and
// starts the simulation
RunResult RunSimulation(const Scenario& scenario);

#endif

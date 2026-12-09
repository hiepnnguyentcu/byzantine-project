#include "src/trace.h"

#include <ostream>
#include <string>

// Quoted puts double quotes around text for JSON.
static std::string Quoted(const std::string& text) {
  return "\"" + text + "\"";
}

// BoolText turns a bool into the JSON words true and false.
static std::string BoolText(bool flag) {
  if (flag) {
    return "true";
  }
  return "false";
}

// PathText joins the process IDs with commas inside square brackets.
std::string PathText(const Path& path) {
  std::string text = "[";
  for (size_t i = 0; i < path.size(); ++i) {
    if (i > 0) {
      text += ",";
    }
    text += std::to_string(path[i]);
  }
  return text + "]";
}

// TraitorsJson lists the traitors as JSON such as [{"id":3,"behavior":"omit"}].
static std::string TraitorsJson(const Scenario& scenario) {
  std::string text = "[";
  for (const auto& entry : scenario.traitors) {
    if (text != "[") {
      text += ",";
    }
    text += "{\"id\":" + std::to_string(entry.first) +
            ",\"behavior\":" + Quoted(entry.second) + "}";
  }
  return text + "]";
}

// WriteRunLine writes the settings and the fixed rules of the run.
static void WriteRunLine(const Scenario& scenario, std::ostream& out) {
  out << "{\"type\":\"run\""
      << ",\"n\":" << scenario.n
      << ",\"m\":" << scenario.m
      << ",\"commander\":" << scenario.commander
      << ",\"order\":" << Quoted(scenario.order)
      << ",\"traitors\":" << TraitorsJson(scenario)
      << ",\"default\":" << Quoted(scenario.default_value)
      << ",\"tie\":" << Quoted(scenario.tie_value)
      << ",\"majority\":\"more votes wins and a tie uses the tie value\""
      << ",\"ordering\":\"depth-first recursion and ascending receiver ids\""
      << ",\"corrupt_rule\":\"send the opposite of the honest value\""
      << ",\"equivocate_rule\":\"even id gets ATTACK and odd id gets RETREAT\""
      << ",\"allow_extra_faults\":" << BoolText(scenario.allow_extra_faults)
      << ",\"theorem_applies\":" << BoolText(TheoremApplies(scenario))
      << ",\"randomness\":\"none\""
      << "}\n";
}

// WriteSendLine writes one send record.
// An omitted message has null as its delivered value.
static void WriteSendLine(const SendRecord& record, std::ostream& out) {
  std::string delivered = "null";
  if (!record.omitted) {
    delivered = Quoted(record.delivered);
  }
  out << "{\"type\":\"send\""
      << ",\"seq\":" << record.seq
      << ",\"round\":" << record.round
      << ",\"depth\":" << record.depth
      << ",\"path\":" << PathText(record.path)
      << ",\"sender\":" << record.sender
      << ",\"receiver\":" << record.receiver
      << ",\"action\":" << Quoted(record.action)
      << ",\"delivered\":" << delivered
      << ",\"omitted\":" << BoolText(record.omitted)
      << ",\"substituted_default\":" << BoolText(record.omitted)
      << "}\n";
}

// WriteDecisionLine writes one loyal lieutenant's decision and its votes.
static void WriteDecisionLine(const Decision& decision, std::ostream& out) {
  out << "{\"type\":\"decision\""
      << ",\"lieutenant\":" << decision.lieutenant
      << ",\"decision\":" << Quoted(decision.value)
      << ",\"inputs\":[";
  for (size_t i = 0; i < decision.inputs.size(); ++i) {
    if (i > 0) {
      out << ",";
    }
    out << "{\"from\":" << decision.inputs[i].from
        << ",\"value\":" << Quoted(decision.inputs[i].value) << "}";
  }
  out << "]}\n";
}

// WriteTotalsLine writes the message counts and the IC1 and IC2 results.
static void WriteTotalsLine(const RunResult& result, std::ostream& out) {
  int omitted = result.attempted_messages - result.delivered_messages;
  out << "{\"type\":\"totals\""
      << ",\"attempted\":" << result.attempted_messages
      << ",\"delivered\":" << result.delivered_messages
      << ",\"omitted\":" << omitted
      << ",\"expected_L\":" << result.expected_messages
      << ",\"matches_recurrence\":"
      << BoolText(result.attempted_messages == result.expected_messages)
      << ",\"ic1\":" << Quoted(result.ic1)
      << ",\"ic2\":" << Quoted(result.ic2)
      << "}\n";
}

// WriteTrace writes the run line first and the totals line last.
void WriteTrace(const Scenario& scenario, const RunResult& result,
                std::ostream& out) {
  WriteRunLine(scenario, out);
  for (const SendRecord& record : result.sends) {
    WriteSendLine(record, out);
  }
  for (const Decision& decision : result.decisions) {
    WriteDecisionLine(decision, out);
  }
  WriteTotalsLine(result, out);
}

// TraitorsText lists the traitors as "3:omit, 5:corrupt" or "none".
static std::string TraitorsText(const Scenario& scenario) {
  if (scenario.traitors.empty()) {
    return "none";
  }
  std::string text;
  for (const auto& entry : scenario.traitors) {
    if (!text.empty()) {
      text += ", ";
    }
    text += std::to_string(entry.first) + ":" + entry.second;
  }
  return text;
}

// PrintSummary prints the settings, each decision with its votes,
// the message counts and the IC1 and IC2 results.
void PrintSummary(const Scenario& scenario, const RunResult& result,
                  std::ostream& out) {
  int omitted = result.attempted_messages - result.delivered_messages;
  out << "OM(" << scenario.m << ") with n=" << scenario.n << ", commander "
      << scenario.commander << " orders " << scenario.order << "\n";
  out << "Traitors: " << TraitorsText(scenario) << "\n";
  out << "Default " << scenario.default_value << ", tie "
      << scenario.tie_value << "\n";
  out << "Theorem applies (n >= 3m+1, at most m traitors): "
      << BoolText(TheoremApplies(scenario)) << "\n";
  for (const Decision& decision : result.decisions) {
    out << "  L" << decision.lieutenant << " decides " << decision.value
        << "; votes";
    for (const Vote& vote : decision.inputs) {
      out << " " << vote.from << ":" << vote.value;
    }
    out << "\n";
  }
  out << "Messages: attempted " << result.attempted_messages
      << ", delivered " << result.delivered_messages << ", omitted "
      << omitted << "\n";
  out << "Recurrence: L(" << scenario.n << "," << scenario.m
      << ") = " << result.expected_messages << ", matches: "
      << BoolText(result.attempted_messages == result.expected_messages)
      << "\n";
  out << "IC1: " << result.ic1 << "   IC2: " << result.ic2 << "\n";
  out << "Trace: " << scenario.trace_path << "\n";
}

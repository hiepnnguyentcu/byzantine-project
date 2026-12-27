---------------------------- MODULE OralMessages ----------------------------
\* Synchronous model of OM(m) that follows src/simulator.cpp.
\* One step of the model sends every message of one round.
\* A traitor can send any value or nothing to each receiver.
EXTENDS Naturals, Sequences, FiniteSets, TLC

CONSTANTS
    N,          \* Total number of processes
    M,          \* Recursion depth and fault bound
    MaxFaults,  \* Largest traitor set to explore
    Commander,  \* Process ID of the commander
    Tie,        \* Value a majority vote returns on a tie
    Default     \* Value a receiver uses for an omitted message

Processes == 0..(N - 1)
Values == {"ATTACK", "RETREAT"}
NoMessage == "NONE"

ASSUME /\ N \in Nat /\ M \in Nat /\ MaxFaults \in Nat
       /\ N >= 2 /\ M <= N - 2
       /\ Commander \in Processes
       /\ Tie \in Values /\ Default \in Values

VARIABLES
    order,     \* Order given by the commander
    traitors,  \* Set of Byzantine processes
    round,     \* Number of completed rounds
    sent       \* Maps each <<path, receiver>> to the message sent

vars == <<order, traitors, round, sent>>

Loyal == Processes \ traitors
LoyalLieutenants == Loyal \ {Commander}
Done == round = M + 1

-----------------------------------------------------------------------------
\* Paths and messages

OnPath(path) == {path[i] : i \in 1..Len(path)}
NotOnPath(path) == Processes \ OnPath(path)
Sender(path) == path[Len(path)]

\* Paths(k) is the set of relay chains of k distinct processes that start
\* at the commander.
RECURSIVE Paths(_)
Paths(k) ==
    IF k = 1
    THEN {<<Commander>>}
    ELSE UNION {{Append(path, id) : id \in NotOnPath(path)} : path \in Paths(k - 1)}

\* Sends(k) is the set of <<path, receiver>> pairs of round k.
Sends(k) == UNION {{path} \X NotOnPath(path) : path \in Paths(k)}

\* Heard is the value the receiver gets on a path.
Heard(path, receiver) ==
    IF sent[<<path, receiver>>] = NoMessage
    THEN Default
    ELSE sent[<<path, receiver>>]

\* HonestValue is the value a loyal sender passes on.
HonestValue(path) ==
    IF Len(path) = 1
    THEN order
    ELSE Heard(SubSeq(path, 1, Len(path) - 1), Sender(path))

\* TraitorChoices is every way the traitors can fill in the given sends.
TraitorChoices(sends) == [sends -> Values \cup {NoMessage}]

-----------------------------------------------------------------------------
\* Decision rule

\* A receiver has one vote from the sender of the path and one vote from
\* each relayer. VoteOf(id) gives the vote that came from process id.
Majority(voters, VoteOf(_)) ==
    LET attack == Cardinality({id \in voters : VoteOf(id) = "ATTACK"})
        retreat == Cardinality(voters) - attack
    IN  IF attack > retreat THEN "ATTACK"
        ELSE IF retreat > attack THEN "RETREAT"
        ELSE Tie

\* Decide is the result a receiver gets from the OM instance led by the
\* last process on the path.
RECURSIVE Decide(_, _)
Decide(path, receiver) ==
    IF Len(path) = M + 1
    THEN Heard(path, receiver)
    ELSE LET relayers == NotOnPath(path) \ {receiver}
             VoteOf(id) == IF id = Sender(path)
                           THEN Heard(path, receiver)
                           ELSE Decide(Append(path, id), receiver)
         IN  Majority(relayers \cup {Sender(path)}, VoteOf)

Decision(id) == Decide(<<Commander>>, id)

-----------------------------------------------------------------------------
\* State machine

Init ==
    /\ order \in Values
    /\ traitors \in {set \in SUBSET Processes : Cardinality(set) <= MaxFaults}
    /\ round = 0
    /\ sent = <<>>

SendRound ==
    /\ ~Done
    /\ round' = round + 1
    /\ LET sends == Sends(round + 1)
           bySender(group) == {send \in sends : Sender(send[1]) \in group}
           honest == [send \in bySender(Loyal) |-> HonestValue(send[1])]
       IN  \E chosen \in TraitorChoices(bySender(traitors)) :
               sent' = sent @@ honest @@ chosen
    /\ UNCHANGED <<order, traitors>>

Spec == Init /\ [][SendRound]_vars /\ WF_vars(SendRound)

-----------------------------------------------------------------------------
\* Properties

TypeOK ==
    /\ order \in Values
    /\ traitors \subseteq Processes
    /\ round \in 0..(M + 1)
    /\ DOMAIN sent = UNION {Sends(k) : k \in 1..round}
    /\ \A send \in DOMAIN sent : sent[send] \in Values \cup {NoMessage}

\* IC1 says all loyal lieutenants decide the same value.
IC1 == Done => \A a, b \in LoyalLieutenants : Decision(a) = Decision(b)

\* IC2 says all loyal lieutenants follow a loyal commander.
IC2 == (Done /\ Commander \in Loyal) =>
           \A id \in LoyalLieutenants : Decision(id) = order

\* MessageCount is the recurrence L(n, m) from the report.
RECURSIVE L(_, _)
L(n, m) == IF m = 0 THEN n - 1 ELSE (n - 1) + (n - 1) * L(n - 1, m - 1)
MessageCount == Done => Cardinality(DOMAIN sent) = L(N, M)

Termination == <>Done
=============================================================================

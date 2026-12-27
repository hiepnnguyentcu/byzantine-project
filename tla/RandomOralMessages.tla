------------------------- MODULE RandomOralMessages -------------------------
\* Sampled version of OralMessages for sizes that are too large to exhaust.
\* The traitors pick one random message for each send.
EXTENDS OralMessages

RandomChoices(sends) ==
    {[send \in sends |-> RandomElement(Values \cup {NoMessage})]}
=============================================================================

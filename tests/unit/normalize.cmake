# Rewrites what the translation cannot reproduce in the output of both sides: the source position
# that testing prefixes a log line with, which the translation writes as "???:1: ", testify's error
# trace, which is empty in the translation, and the durations of the tests.
string(REGEX REPLACE "[A-Za-z0-9_]+\\.go:[0-9]+: " "???:1: " stdout "${stdout}")
string(REGEX REPLACE "Error Trace:\t[^\n]*" "Error Trace:\t" stdout "${stdout}")
string(REGEX REPLACE "\\([0-9]+\\.[0-9][0-9]s\\)" "(0.00s)" stdout "${stdout}")

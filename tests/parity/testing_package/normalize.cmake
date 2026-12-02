# A translated program has no source positions, so a log line starts with "???:1: " where Go writes
# the file and line of the call. A test's duration is a timing.
string(REGEX REPLACE "(\n *)[A-Za-z0-9_]+\\.go:[0-9]+: " "\\1???:1: " actual_stdout "${actual_stdout}")
string(REGEX REPLACE "\\([0-9]+\\.[0-9][0-9]s\\)" "(0.00s)" actual_stdout "${actual_stdout}")

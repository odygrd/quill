# The latency of the LOG_ macros in synchronous mode, where the log call writes the message to the file itself. The
# harness and the log statements are those of ../hot_path_latency, only the setup is different.
add_hot_path_latency_benchmark(sync SOURCE ../hot_path_latency/quill_hot_path_latency.cpp
        SETUP quill_hot_path_latency_sync_setup.cpp
        PAYLOADS int_int_double int_int_largestr multi_str SCENARIOS burst single)

"""This example logs from Python.

Build quill_c_api.cpp as a shared library and pass its path: python3 log_from_python.py ./libquill_c_api.so
"""

import atexit
import ctypes
import inspect
import os
import sys

LOG_LEVEL_INFO = 4  # QUILL_LOG_LEVEL_INFO
ARG_STRING = 6  # QUILL_ARG_STRING


class StringArg(ctypes.Structure):
    """A quill_arg that holds a string."""

    _fields_ = [("type", ctypes.c_int), ("string_value", ctypes.c_char_p)]


# Loads the library. CDLL gives up the interpreter lock (GIL) during a call, so that the other threads run
# while a call waits
quill = ctypes.CDLL(sys.argv[1])
quill.quill_simple_logger.restype = ctypes.c_void_p
quill.quill_flush_log.restype = None
quill.quill_flush_log.argtypes = [ctypes.c_void_p]
quill.quill_stop.restype = None

# PyDLL keeps the lock. A log call is short, and while another thread is busy, getting the lock back can
# take 5 ms
quill_log = ctypes.PyDLL(sys.argv[1]).quill_log
quill_log.restype = None
quill_log.argtypes = [
    ctypes.c_void_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p,
    ctypes.POINTER(StringArg), ctypes.c_size_t
]

# Writes the remaining messages before the program ends
atexit.register(quill.quill_stop)

# The bytes of each file name. quill_log() does not copy them, so they are added once, with setdefault(),
# and never replaced
file_names = {}


class Logger:
    """Writes to "stdout", "stderr" or a file."""

    def __init__(self, output):
        self._logger = quill.quill_simple_logger(os.fsencode(output))

    def info(self, message):
        """Logs a message with the file and line of the caller."""
        # Without a caller, as in atexit.register(logger.info, "End"), it is this function itself
        caller = inspect.currentframe().f_back or inspect.currentframe()
        path = caller.f_code.co_filename
        file_name = file_names.get(path) or file_names.setdefault(path, os.fsencode(path))
        text = StringArg(ARG_STRING, str(message).encode(errors="replace"))
        quill_log(self._logger, LOG_LEVEL_INFO, file_name, caller.f_lineno, None, b"{}", text, 1)

    def flush(self):
        """Waits until the messages of this thread are written."""
        quill.quill_flush_log(self._logger)


if __name__ == "__main__":
    logger = Logger("stdout")
    logger.info("Hello from Python!")
    logger.info(f"Request {42} took {12.5:.2f} ms")

"""This example logs from Python. Its argument is a shared library of quill_c_api.cpp."""

import ctypes
import sys

LOG_LEVEL_INFO = 4  # QUILL_LOG_LEVEL_INFO
ARG_INT = 2  # QUILL_ARG_INT
ARG_STRING = 6  # QUILL_ARG_STRING


class Value(ctypes.Union):
    """The value of a quill_arg, with the members that this example uses."""

    _fields_ = [("int_value", ctypes.c_longlong), ("string_value", ctypes.c_char_p)]


class Arg(ctypes.Structure):
    """A quill_arg."""

    _fields_ = [("type", ctypes.c_int), ("value", Value)]


quill = ctypes.CDLL(sys.argv[1])
quill.quill_simple_logger.restype = ctypes.c_void_p
quill.quill_log.argtypes = [
    ctypes.c_void_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_char_p,
    ctypes.POINTER(Arg), ctypes.c_size_t
]

logger = quill.quill_simple_logger(b"stdout")

args = (Arg * 2)(Arg(ARG_STRING, Value(string_value=b"Python")), Arg(ARG_INT, Value(int_value=42)))
quill.quill_log(logger, LOG_LEVEL_INFO, b"log_from_python.py", 33, None, b"Hello from {}! Request {}", args, 2)

quill.quill_stop()

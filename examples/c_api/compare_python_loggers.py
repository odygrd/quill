"""Compares Quill with popular Python loggers. It needs loguru, structlog and orjson.

Run it like log_from_python.py: python3 compare_python_loggers.py ./libquill_c_api.so
"""

import functools
import logging
import logging.handlers
import queue
import statistics
import tempfile
import threading
import time

import loguru
import orjson
import structlog
from log_from_python import Logger, quill

# Every logger writes the time, the thread, the file and line of the call, the level and the message to a
# file. Each open function returns the log function, and one that waits until all messages are written


def open_quill(path):
    """The backend thread of Quill writes the file."""
    return Logger(path).info, quill.quill_stop


def open_logging(path, use_queue=False):
    """The log call writes the file, or another Python thread does with a queue."""
    file_handler = logging.FileHandler(path)
    file_handler.setFormatter(
        logging.Formatter("%(asctime)s [%(thread)d] %(filename)s:%(lineno)d %(levelname)s %(message)s"))
    logger = logging.getLogger(path)
    logger.setLevel(logging.INFO)

    if not use_queue:
        logger.addHandler(file_handler)
        return logger.info, file_handler.close

    records = queue.SimpleQueue()
    logger.addHandler(logging.handlers.QueueHandler(records))
    listener = logging.handlers.QueueListener(records, file_handler)
    listener.start()
    return logger.info, listener.stop


def open_structlog(path):
    """The log call writes the file, as JSON: the fastest setup that the documentation of structlog gives."""
    processors = structlog.processors
    parameter = processors.CallsiteParameter
    file = open(path, "wb")
    structlog.configure(
        processors=[
            processors.add_log_level,
            processors.TimeStamper(fmt="iso", utc=True),
            processors.CallsiteParameterAdder([parameter.THREAD, parameter.FILENAME, parameter.LINENO]),
            processors.JSONRenderer(serializer=orjson.dumps),
        ],
        wrapper_class=structlog.make_filtering_bound_logger(logging.INFO),
        logger_factory=structlog.BytesLoggerFactory(file),
        cache_logger_on_first_use=True)
    return structlog.get_logger().info, file.close


def open_loguru(path, enqueue=False):
    """The log call writes the file, or another Python thread does with enqueue."""
    loguru.logger.remove()
    loguru.logger.add(
        path, enqueue=enqueue, format="{time:YYYY-MM-DD HH:mm:ss.SSSSSS} [{thread.id}] {file}:{line} {level} {message}")
    return loguru.logger.info, loguru.logger.remove


def time_of_log_call(log, calls):
    """Returns the median time of a log call in microseconds."""
    times = []

    for i in range(calls):
        start = time.perf_counter()
        log(f"Request {i} took {i * 0.5:.2f} ms")
        times.append(time.perf_counter() - start)

    return statistics.median(times) * 1e6


def time_next_to_busy_thread(log, calls):
    """Returns the same while another thread runs Python code."""
    done = threading.Event()

    def work():
        while not done.is_set():
            sum(range(1000))

    thread = threading.Thread(target=work, daemon=True)
    thread.start()
    result = time_of_log_call(log, calls)
    done.set()
    thread.join()
    return result


def messages_per_second(log, wait_until_written, messages):
    """Returns how many messages the logger writes to the file in a second."""
    start = time.perf_counter()

    for i in range(messages):
        log(f"Request {i} took {i * 0.5:.2f} ms")

    wait_until_written()
    return messages / (time.perf_counter() - start)


def main():
    """Prints a line for each logger."""
    loggers = {
        "Quill": open_quill,
        "logging": open_logging,
        "logging with a queue": functools.partial(open_logging, use_queue=True),
        "structlog": open_structlog,
        "loguru": open_loguru,
        "loguru with enqueue": functools.partial(open_loguru, enqueue=True),
    }

    print(f"{'':22}{'Messages per second':>20}{'Log call':>14}{'Another thread busy':>24}")

    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as directory:
        for name, open_logger in loggers.items():
            log, wait_until_written = open_logger(f"{directory}/{name}.log")

            # The pauses let the thread that writes the file catch up
            alone = time_of_log_call(log, 10_000)
            time.sleep(0.5)
            busy = time_next_to_busy_thread(log, 300)
            time.sleep(0.5)
            speed = messages_per_second(log, wait_until_written, 50_000)

            print(f"{name:22}{speed:20,.0f}{alone:11.1f} us{busy:21.1f} us")


if __name__ == "__main__":
    main()

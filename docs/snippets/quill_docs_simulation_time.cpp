#include "quill/Backend.h"
#include "quill/Frontend.h"
#include "quill/LogMacros.h"
#include "quill/Logger.h"
#include "quill/UserClockSource.h"
#include "quill/sinks/ConsoleSink.h"

#include <atomic>
#include <cstdint>
#include <utility>

/** Returns the nanoseconds since the start of the simulation */
class SimulationClock final : public quill::UserClockSource
{
public:
  uint64_t now() const noexcept override { return _time_ns.load(std::memory_order_relaxed); }

  void advance(uint64_t time_ns) { _time_ns.fetch_add(time_ns, std::memory_order_relaxed); }

private:
  std::atomic<uint64_t> _time_ns{0};
};

int main()
{
  // The logger keeps a reference to the clock
  SimulationClock clock;

  quill::Backend::start();

  auto console_sink = quill::Frontend::create_or_get_sink<quill::ConsoleSink>("simulation_console");

  // The time starts at zero: print it without a date, and in GMT to avoid the UTC offset
  quill::PatternFormatterOptions const pattern{"%(time) %(log_level:<9) %(logger:<6) %(message)",
                                               "%H:%M:%S.%Qns", quill::Timezone::GmtTime};

  quill::Logger* logger = quill::Frontend::create_or_get_logger(
    "fifo", std::move(console_sink), pattern, quill::ClockSource::custom(clock));

  constexpr uint64_t clock_period_ns{4};

  for (uint64_t cycle = 0; cycle < 600; ++cycle)
  {
    // At most once per microsecond of simulated time
    LOG_INFO_LIMIT_AT(1000, clock.now(), logger, "Cycle {}", cycle);

    if (cycle == 300)
    {
      LOG_WARNING(logger, "Almost full, level={}", 14);
    }

    clock.advance(clock_period_ns);
  }

  logger->flush_log();
}

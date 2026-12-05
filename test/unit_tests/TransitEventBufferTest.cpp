#include "DocTestExtensions.h"
#include "doctest/doctest.h"

#include "quill/backend/TransitEventBuffer.h"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

TEST_SUITE_BEGIN("TransitEventBuffer");

using namespace quill;
using namespace quill::detail;

/***/
TEST_CASE("transit_event_move_keeps_runtime_metadata")
{
  static_assert(std::is_nothrow_move_constructible_v<TransitEvent>);
  static_assert(std::is_nothrow_move_assignable_v<TransitEvent>);

  TransitEvent source;
  source.ensure_runtime_metadata().set("file.cpp", 7u, "function", "", "runtime {}", LogLevel::Info);
  source.macro_metadata = &source.extra_data->runtime_metadata->macro_metadata;

  TransitEvent moved_to{std::move(source)};
  REQUIRE_EQ(moved_to.macro_metadata, &moved_to.extra_data->runtime_metadata->macro_metadata);
  REQUIRE_STREQ(moved_to.macro_metadata->message_format(), "runtime {}");

  TransitEvent assigned_to;
  assigned_to = std::move(moved_to);
  REQUIRE_EQ(assigned_to.macro_metadata, &assigned_to.extra_data->runtime_metadata->macro_metadata);
  REQUIRE_STREQ(assigned_to.macro_metadata->message_format(), "runtime {}");
}

/***/
TEST_CASE("runtime_metadata_truncates_oversized_file_path")
{
  std::string file_path(65'530, 'a');
  file_path += "/forwarded.cpp";

  TransitEvent::RuntimeMetadata const runtime_metadata{
    file_path.c_str(), 42u, "forwarded", "", "message", LogLevel::Info};

  std::string_view const file_name = runtime_metadata.macro_metadata.file_name();
  REQUIRE_EQ(file_name.size(), std::string_view{"forwarded.cpp"}.size());
  REQUIRE_EQ(file_name, std::string_view{"forwarded.cpp"});
  REQUIRE_STREQ(runtime_metadata.macro_metadata.line(), "42");
  REQUIRE_STREQ(runtime_metadata.macro_metadata.short_source_location(), "forwarded.cpp:42");
}

/***/
TEST_CASE("runtime_metadata_reuse_updates_changed_fields")
{
  TransitEvent::RuntimeMetadata runtime_metadata{
    "first/path.cpp", 42u, "first_function", "first_tag", "value {name}", LogLevel::Info};

  REQUIRE_EQ(runtime_metadata.macro_metadata.full_path(), std::string_view{"first/path.cpp"});
  REQUIRE_STREQ(runtime_metadata.macro_metadata.line(), "42");
  REQUIRE_STREQ(runtime_metadata.macro_metadata.caller_function(), "first_function");
  REQUIRE_STREQ(runtime_metadata.macro_metadata.tags(), "first_tag");
  REQUIRE_STREQ(runtime_metadata.macro_metadata.message_format(), "value {name}");
  REQUIRE(runtime_metadata.macro_metadata.has_named_args());

  runtime_metadata.set("first/path.cpp", 42u, "first_function", "first_tag", "value {name}", LogLevel::Info);
  REQUIRE_STREQ(runtime_metadata.macro_metadata.line(), "42");

  runtime_metadata.set("second.cpp", 7u, "fn", nullptr, "value {}", LogLevel::Warning);
  REQUIRE_EQ(runtime_metadata.macro_metadata.full_path(), std::string_view{"second.cpp"});
  REQUIRE_STREQ(runtime_metadata.macro_metadata.line(), "7");
  REQUIRE_STREQ(runtime_metadata.macro_metadata.caller_function(), "fn");
  REQUIRE_EQ(runtime_metadata.macro_metadata.tags(), nullptr);
  REQUIRE_STREQ(runtime_metadata.macro_metadata.message_format(), "value {}");
  REQUIRE_EQ(runtime_metadata.macro_metadata.log_level(), LogLevel::Warning);
  REQUIRE_FALSE(runtime_metadata.macro_metadata.has_named_args());

  runtime_metadata.set(nullptr, 99u, nullptr, nullptr, nullptr, LogLevel::Error);
  REQUIRE_EQ(runtime_metadata.macro_metadata.full_path(), std::string_view{});
  REQUIRE_STREQ(runtime_metadata.macro_metadata.line(), "");
  REQUIRE_STREQ(runtime_metadata.macro_metadata.caller_function(), "");
  REQUIRE_STREQ(runtime_metadata.macro_metadata.message_format(), "");
  REQUIRE_EQ(runtime_metadata.macro_metadata.log_level(), LogLevel::Error);
}

/***/
TEST_CASE("transit_event_unbounded_buffer")
{
  TransitEventBuffer bte{4};

  REQUIRE_FALSE(bte.front());
  REQUIRE(bte.empty());
  REQUIRE_EQ(bte.size(), 0);

  for (size_t i = 0; i < 128; ++i)
  {
    {
      TransitEvent* te1 = bte.back();
      REQUIRE(te1);

      te1->extra_data = std::make_unique<TransitEvent::ExtraData>();
      te1->extra_data->named_args.clear();
      te1->extra_data->named_args.emplace_back(std::string{"test1"} + std::to_string(i), std::string{});
      bte.push_back();
    }

    REQUIRE_EQ(bte.size(), i * 4 + 1);

    {
      TransitEvent* te2 = bte.back();
      REQUIRE(te2);

      te2->extra_data = std::make_unique<TransitEvent::ExtraData>();
      te2->extra_data->named_args.clear();
      te2->extra_data->named_args.emplace_back(std::string{"test2"} + std::to_string(i), std::string{});
      bte.push_back();
    }

    REQUIRE_EQ(bte.size(), i * 4 + 2);

    {
      TransitEvent* te3 = bte.back();
      REQUIRE(te3);

      te3->extra_data = std::make_unique<TransitEvent::ExtraData>();
      te3->extra_data->named_args.clear();
      te3->extra_data->named_args.emplace_back(std::string{"test3"} + std::to_string(i), std::string{});
      bte.push_back();
    }

    REQUIRE_EQ(bte.size(), i * 4 + 3);

    {
      TransitEvent* te4 = bte.back();
      REQUIRE(te4);

      te4->extra_data = std::make_unique<TransitEvent::ExtraData>();
      te4->extra_data->named_args.clear();
      te4->extra_data->named_args.emplace_back(std::string{"test4"} + std::to_string(i), std::string{});
      bte.push_back();
    }

    REQUIRE_EQ(bte.size(), i * 4 + 4);
  }

  for (size_t i = 0; i < 128; ++i)
  {
    // read
    {
      TransitEvent* te1 = bte.front();
      REQUIRE(te1);
      std::string const expected = std::string{"test1"} + std::to_string(i);
      REQUIRE_STREQ(te1->extra_data->named_args[0].first.data(), expected.data());
      bte.pop_front();
    }

    REQUIRE_EQ(bte.size(), (128 - i) * 4 - 1);

    {
      TransitEvent* te2 = bte.front();
      REQUIRE(te2);
      std::string const expected = std::string{"test2"} + std::to_string(i);
      REQUIRE_STREQ(te2->extra_data->named_args[0].first.data(), expected.data());
      bte.pop_front();
    }

    REQUIRE_EQ(bte.size(), (128 - i) * 4 - 2);

    {
      TransitEvent* te3 = bte.front();
      REQUIRE(te3);
      std::string const expected = std::string{"test3"} + std::to_string(i);
      REQUIRE_STREQ(te3->extra_data->named_args[0].first.data(), expected.data());
      bte.pop_front();
    }

    REQUIRE_EQ(bte.size(), (128 - i) * 4 - 3);

    {
      TransitEvent* te4 = bte.front();
      REQUIRE(te4);
      std::string const expected = std::string{"test4"} + std::to_string(i);
      REQUIRE_STREQ(te4->extra_data->named_args[0].first.data(), expected.data());
      bte.pop_front();
    }

    REQUIRE_EQ(bte.size(), (128 - i) * 4 - 4);
  }

  REQUIRE_FALSE(bte.front());
  REQUIRE(bte.empty());
  REQUIRE_EQ(bte.size(), 0);
}

/***/
TEST_CASE("transit_event_large_format_buffer_with_reallocations")
{
  // Messages of random sizes [20, 512] fill many blocks of the message arena, while the events
  // trigger several reallocations of the buffer
  TransitEventBuffer bte{4};

  std::vector<std::pair<size_t, std::string>> expected_data;
  std::srand(static_cast<unsigned>(std::time(nullptr)));

  // Generate and store events with varying buffer sizes, triggering multiple reallocations
  for (size_t iteration = 0; iteration < 10000; ++iteration)
  {
    size_t buffer_size = 20 + static_cast<size_t>(std::rand() % 493); // Random size [20, 512]
    std::string large_string(buffer_size, 'A' + static_cast<char>(iteration % 26));

    TransitEvent* te = bte.back();
    REQUIRE(te);

    // Also store named args with iteration number for validation
    te->extra_data = std::make_unique<TransitEvent::ExtraData>();
    te->extra_data->named_args.clear();
    te->extra_data->named_args.emplace_back("iteration_" + std::to_string(iteration), std::to_string(buffer_size));

    expected_data.emplace_back(buffer_size, large_string);

    // Call back multiple times for additional testing
    for (size_t j = 0; j < 3; ++j)
    {
      // Each call returns the same record and starts its message again
      bte.back_message().append(large_string.data(), large_string.data() + large_string.size());

      TransitEvent* te2 = bte.back();
      REQUIRE_EQ(te2, te);
      REQUIRE_EQ(bte.back_message().size(), 0);
    }

    bte.back_message().append(large_string.data(), large_string.data() + large_string.size());
    bte.push_back();

    // Verify the buffer is handling reallocation correctly
    REQUIRE_EQ(bte.size(), iteration + 1);
  }

  // Verify all data integrity after multiple reallocations
  for (size_t i = 0; i < expected_data.size(); ++i)
  {
    // Call front multiple times for additional testing
    for (size_t j = 0; j < 3; ++j)
    {
      TransitEvent* te = bte.front();
      REQUIRE(te);

      // Check formatted_msg content and size
      REQUIRE_EQ(te->formatted_msg.size(), expected_data[i].first);
      std::string_view actual_msg(te->formatted_msg.data(), te->formatted_msg.size());
      REQUIRE_EQ(actual_msg, expected_data[i].second);

      // Verify named_args are intact
      std::string expected_key = "iteration_" + std::to_string(i);
      std::string expected_value = std::to_string(expected_data[i].first);
      REQUIRE_STREQ(te->extra_data->named_args[0].first.data(), expected_key.data());
      REQUIRE_STREQ(te->extra_data->named_args[0].second.data(), expected_value.data());
    }

    bte.pop_front();
  }

  REQUIRE(bte.empty());
}

/***/
TEST_CASE("transit_event_buffer_shrink_and_regrow")
{
  // Test shrinking buffer and then growing again to detect memory issues
  TransitEventBuffer bte{4};

  // Phase 1: Fill buffer to trigger expansion
  std::vector<std::string> phase1_data;
  for (size_t i = 0; i < 32; ++i)
  {
    std::string data = "phase1_" + std::to_string(i);
    phase1_data.push_back(data);

    TransitEvent* te = bte.back();
    REQUIRE(te);

    bte.back_message().append(data.data(), data.data() + data.size());

    te->extra_data = std::make_unique<TransitEvent::ExtraData>();
    te->extra_data->named_args.clear();
    te->extra_data->named_args.emplace_back(data, std::to_string(i));

    bte.push_back();
  }

  size_t expanded_capacity = bte.capacity();
  REQUIRE_GT(expanded_capacity, 4);
  REQUIRE_EQ(bte.size(), 32);

  // Phase 2: Empty the buffer
  for (size_t i = 0; i < phase1_data.size(); ++i)
  {
    TransitEvent* te = bte.front();
    REQUIRE(te);
    std::string_view msg(te->formatted_msg.data(), te->formatted_msg.size());
    REQUIRE_EQ(msg, phase1_data[i]);
    bte.pop_front();
  }

  REQUIRE(bte.empty());
  REQUIRE_EQ(bte.popped_events(), phase1_data.size());

  // Phase 3: Request shrink and verify
  bte.request_shrink();
  bte.try_shrink();
  REQUIRE_EQ(bte.capacity(), 4);                       // Should shrink back to initial
  REQUIRE_EQ(bte.popped_events(), phase1_data.size()); // Does not start again

  // Phase 4: Regrow with large buffers and verify data integrity
  std::vector<std::pair<std::string, size_t>> phase4_data;
  for (size_t i = 0; i < 50; ++i)
  {
    size_t buffer_size = 100 + (i * 7); // Varying sizes starting from 100
    std::string large_data(buffer_size, 'Z' - static_cast<char>(i % 26));
    phase4_data.emplace_back(large_data, buffer_size);

    TransitEvent* te = bte.back();
    REQUIRE(te);

    bte.back_message().append(large_data.data(), large_data.data() + large_data.size());

    te->extra_data = std::make_unique<TransitEvent::ExtraData>();
    te->extra_data->named_args.clear();
    te->extra_data->named_args.emplace_back("regrow_" + std::to_string(i), std::to_string(buffer_size));

    bte.push_back();
  }

  REQUIRE_GT(bte.capacity(), 4); // Should have expanded again
  REQUIRE_EQ(bte.size(), 50);

  // Phase 5: Verify all data after shrink/regrow cycle
  for (size_t i = 0; i < phase4_data.size(); ++i)
  {
    TransitEvent* te = bte.front();
    REQUIRE(te);

    REQUIRE_EQ(te->formatted_msg.size(), phase4_data[i].second);
    std::string_view actual(te->formatted_msg.data(), te->formatted_msg.size());
    REQUIRE_EQ(actual, phase4_data[i].first);

    std::string expected_key = "regrow_" + std::to_string(i);
    REQUIRE_STREQ(te->extra_data->named_args[0].first.data(), expected_key.data());

    bte.pop_front();
  }

  REQUIRE(bte.empty());
}

/***/
TEST_CASE("transit_event_buffer_interleaved_operations")
{
  // Test interleaving push/pop operations with varying buffer sizes to stress test reallocation
  TransitEventBuffer bte{2};

  std::vector<std::pair<std::string, size_t>> active_data;
  size_t total_operations = 0;

  std::srand(static_cast<unsigned>(std::time(nullptr)) + 42);

  for (size_t cycle = 0; cycle < 20; ++cycle)
  {
    // Push phase: Add 10-20 events with varying sizes
    size_t push_count = 10 + static_cast<size_t>(std::rand() % 11);
    for (size_t i = 0; i < push_count; ++i)
    {
      size_t buffer_size = 50 + static_cast<size_t>(std::rand() % 400); // [50, 449]
      std::string data(buffer_size, 'a' + static_cast<char>((total_operations + i) % 26));
      std::string key = "cycle" + std::to_string(cycle) + "_item" + std::to_string(i);

      TransitEvent* te = bte.back();
      REQUIRE(te);

      // Test formatted_msg with messages of different sizes
      bte.back_message().append(data.data(), data.data() + data.size());

      // Test extra_data with named_args
      te->extra_data = std::make_unique<TransitEvent::ExtraData>();
      te->extra_data->named_args.clear();
      te->extra_data->named_args.emplace_back(key, std::to_string(buffer_size));

      active_data.emplace_back(data, buffer_size);
      bte.push_back();
    }

    total_operations += push_count;
    REQUIRE_EQ(bte.size(), active_data.size());

    // Pop phase: Remove 5-15 events and verify their content
    size_t pop_count = std::min(static_cast<size_t>(5 + (std::rand() % 11)), active_data.size());
    for (size_t i = 0; i < pop_count; ++i)
    {
      TransitEvent* te = bte.front();
      REQUIRE(te);

      // Verify formatted_msg content matches
      REQUIRE_EQ(te->formatted_msg.size(), active_data[0].second);
      std::string_view actual_msg(te->formatted_msg.data(), te->formatted_msg.size());
      REQUIRE_EQ(actual_msg, active_data[0].first);

      // Verify named_args are valid
      REQUIRE(te->extra_data);
      REQUIRE_EQ(te->extra_data->named_args.size(), 1);
      REQUIRE_EQ(te->extra_data->named_args[0].second, std::to_string(active_data[0].second));

      bte.pop_front();
      active_data.erase(active_data.begin());
    }

    REQUIRE_EQ(bte.size(), active_data.size());

    // The count of removed events does not start again when the buffer expands
    REQUIRE_EQ(bte.popped_events(), total_operations - active_data.size());
  }

  // Final verification: drain remaining events
  while (!active_data.empty())
  {
    TransitEvent* te = bte.front();
    REQUIRE(te);

    REQUIRE_EQ(te->formatted_msg.size(), active_data[0].second);
    std::string_view actual_msg(te->formatted_msg.data(), te->formatted_msg.size());
    REQUIRE_EQ(actual_msg, active_data[0].first);

    bte.pop_front();
    active_data.erase(active_data.begin());
  }

  REQUIRE(bte.empty());
  REQUIRE_EQ(bte.size(), 0);
}

/***/
TEST_CASE("transit_event_buffer_shrink_flag_with_move_semantics")
{
  // Test that _shrink_requested flag is properly handled during move operations
  TransitEventBuffer bte1{4};

  // Fill and then empty the buffer
  for (size_t i = 0; i < 10; ++i)
  {
    TransitEvent* te = bte1.back();
    REQUIRE(te);
    std::string data = "test_" + std::to_string(i);
    bte1.back_message().append(data.data(), data.data() + data.size());
    bte1.push_back();
  }

  REQUIRE_GT(bte1.capacity(), 4);

  // Drain the buffer
  while (!bte1.empty())
  {
    bte1.pop_front();
  }

  // Request shrink
  bte1.request_shrink();

  // Move construct a new buffer
  TransitEventBuffer bte2{std::move(bte1)};

  // The shrink request should be preserved in bte2
  // Try to shrink bte2
  bte2.try_shrink();

  REQUIRE_EQ(bte2.capacity(), 4);
}

/***/
TEST_CASE("transit_event_copy_to_backtrace_scenario")
{
  // This simulates the backtrace scenario in BackendWorker where copy_to() is used
  // See BackendWorker.h:851-852
  TransitEventBuffer bte{4};

  // Create a complex transit event
  TransitEvent* te1 = bte.back();
  REQUIRE(te1);

  std::string large_msg(300, 'A');
  bte.back_message().append(large_msg.data(), large_msg.data() + large_msg.size());

  te1->extra_data = std::make_unique<TransitEvent::ExtraData>();
  te1->extra_data->named_args.emplace_back("key1", "value1");
  te1->extra_data->named_args.emplace_back("key2", "value2");

  bte.push_back();

  // Now simulate the backtrace copy scenario
  TransitEvent* original = bte.front();
  REQUIRE(original);

  TransitEvent copy_event;
  original->copy_to(copy_event, bte.stores_front_metadata());

  // Verify the copy is correct. It refers to the message of the original, which the buffer
  // stores: BacktraceStorage::store() is what gives a copy a message of its own
  REQUIRE_EQ(copy_event.formatted_msg.size(), 300);
  REQUIRE_EQ(std::string_view(copy_event.formatted_msg.data(), copy_event.formatted_msg.size()), large_msg);
  REQUIRE_EQ(copy_event.formatted_msg.data(), original->formatted_msg.data());

  REQUIRE(copy_event.extra_data);
  REQUIRE_EQ(copy_event.extra_data->named_args.size(), 2);
  REQUIRE_EQ(copy_event.extra_data->named_args[0].first, "key1");
  REQUIRE_EQ(copy_event.extra_data->named_args[1].second, "value2");

  // Modify original and verify the extra data of the copy is unaffected
  original->extra_data->named_args[0].second = "MODIFIED";
  REQUIRE_EQ(copy_event.extra_data->named_args[0].second, "value1");

  bte.pop_front();
  REQUIRE(bte.empty());
}

/***/
TEST_CASE("transit_event_formatted_msg_validity_after_expansion")
{
  // Expansion moves the events to new storage. Their messages stay where they are in the
  // message arena
  TransitEventBuffer bte{2};

  std::vector<std::string> const messages{"test_0", std::string(150, 'Y'), std::string(200, 'X')};

  // Fill buffer to capacity to trigger expansion on next back()
  for (size_t i = 0; i < 2; ++i)
  {
    TransitEvent* te = bte.back();
    REQUIRE(te);

    bte.back_message().append(messages[i].data(), messages[i].data() + messages[i].size());

    bte.push_back();
  }

  REQUIRE_EQ(bte.size(), 2);
  REQUIRE_EQ(bte.capacity(), 2);

  // Next back() call will trigger expansion
  TransitEvent* te_new = bte.back();
  REQUIRE(te_new);

  // Verify we can use it safely
  bte.back_message().append(messages[2].data(), messages[2].data() + messages[2].size());

  bte.push_back();

  // Verify capacity increased
  REQUIRE_GT(bte.capacity(), 2);
  REQUIRE_EQ(bte.size(), 3);

  // Verify every event kept its message
  for (std::string const& message : messages)
  {
    TransitEvent* te = bte.front();
    REQUIRE(te);
    REQUIRE_EQ(std::string_view(te->formatted_msg.data(), te->formatted_msg.size()), message);
    bte.pop_front();
  }

  REQUIRE(bte.empty());
}

/***/
TEST_CASE("transit_event_buffer_mask_consistency_during_expansion")
{
  TransitEventBuffer bte{4};

  // Fill completely
  for (size_t i = 0; i < 4; ++i)
  {
    TransitEvent* te = bte.back();
    te->timestamp = i * 100;
    te->logger_base = reinterpret_cast<detail::LoggerBase*>(static_cast<uintptr_t>(i + 1));
    bte.push_back();
  }

  // Pop 2 to create wraparound scenario
  bte.pop_front();
  bte.pop_front();

  // Add 2 more - these will use positions 0 and 1 (wraparound)
  for (size_t i = 0; i < 2; ++i)
  {
    TransitEvent* te = bte.back();
    te->timestamp = (i + 10) * 100;
    te->logger_base = reinterpret_cast<detail::LoggerBase*>(static_cast<uintptr_t>(i + 10));
    bte.push_back();
  }

  // Now buffer is full again: positions [0,1,2,3] with reader at 2
  REQUIRE_EQ(bte.size(), 4);
  REQUIRE_EQ(bte.capacity(), 4);

  // Next back() will expand
  TransitEvent* te_expand = bte.back();
  REQUIRE(te_expand);

  // After expansion, verify all existing events are still accessible with correct data
  REQUIRE_EQ(bte.capacity(), 8);

  // Set the new event
  te_expand->timestamp = 2000;
  te_expand->logger_base = reinterpret_cast<detail::LoggerBase*>(static_cast<uintptr_t>(99));
  bte.push_back();

  // Verify all 5 events
  std::vector<uint64_t> expected_timestamps = {200, 300, 1000, 1100, 2000};
  for (auto const expected_timestamp : expected_timestamps)
  {
    TransitEvent* te = bte.front();
    REQUIRE(te);
    REQUIRE_EQ(te->timestamp, expected_timestamp);
    REQUIRE(te->logger_base);
    bte.pop_front();
  }

  REQUIRE(bte.empty());
}

/***/
TEST_CASE("transit_event_buffer_stress_test")
{
  TransitEventBuffer bte{4};

  size_t constexpr total_events = 200;

  std::srand(static_cast<unsigned>(std::time(nullptr)) + 12345);

  size_t global_event_id = 0;

  for (size_t iteration = 0; iteration < 64; ++iteration)
  {
    // Phase 1: Push total_events (will trigger multiple reallocations)
    for (size_t push_idx = 0; push_idx < total_events; ++push_idx)
    {
      TransitEvent* te = bte.back();
      REQUIRE(te);

      // Populate with large formatted_msg (20 to 8192 bytes) to stress memory
      size_t msg_size = 20 + static_cast<size_t>(std::rand() % 8173);
      fmtquill::detail::buffer<char>& formatted_msg = bte.back_message();

      // Fill with recognizable pattern
      char pattern_char = 'A' + (global_event_id % 26);
      for (size_t i = 0; i < msg_size; ++i)
      {
        formatted_msg.push_back(pattern_char);
      }
      te->timestamp = global_event_id;

      REQUIRE_EQ(formatted_msg.size(), msg_size);

      bte.push_back();
      REQUIRE_EQ(te->formatted_msg.size(), msg_size);
      global_event_id++;
    }

    REQUIRE_EQ(bte.size(), total_events);

    // Phase 2: Pop all total_events and verify
    for (size_t pop_idx = 0; pop_idx < total_events; ++pop_idx)
    {
      TransitEvent* te = bte.front();
      REQUIRE(te);

      size_t expected_id = (iteration * total_events) + pop_idx;

      REQUIRE_EQ(te->timestamp, expected_id);

      // Verify formatted_msg pattern
      char expected_char = 'A' + (expected_id % 26);
      for (size_t i = 0; i < te->formatted_msg.size(); ++i)
      {
        REQUIRE_EQ(te->formatted_msg[i], expected_char);
      }

      bte.pop_front();
    }

    REQUIRE(bte.empty());
    REQUIRE_EQ(bte.size(), 0);

    // Phase 3: Shrink every 5 iterations
    if ((iteration + 1) % 5 == 0)
    {
      bte.request_shrink();
      bte.try_shrink();
      REQUIRE_EQ(bte.capacity(), 4); // Should shrink back to initial capacity
    }
  }

  REQUIRE(bte.empty());
  REQUIRE_EQ(global_event_id, 12800);
}

/***/
TEST_CASE("transit_event_buffer_stores_messages_in_event_order")
{
  TransitEventBuffer bte{4};

  std::string const first_msg{"first message"};
  std::string const third_msg{"third message"};

  TransitEvent* first = bte.back();
  bte.back_message().append(first_msg.data(), first_msg.data() + first_msg.size());
  bte.push_back();
  REQUIRE_EQ(first->formatted_msg, first_msg);

  // An event that is pushed without writing a message, such as a flush, has none
  TransitEvent* second = bte.back();
  bte.push_back();
  REQUIRE(second->formatted_msg.empty());

  // A message that was written for an event that is not pushed is dropped by the next back()
  TransitEvent* third = bte.back();
  std::string const dropped_msg{"dropped message"};
  bte.back_message().append(dropped_msg.data(), dropped_msg.data() + dropped_msg.size());

  REQUIRE_EQ(bte.back(), third);
  bte.back_message().append(third_msg.data(), third_msg.data() + third_msg.size());
  bte.push_back();
  REQUIRE_EQ(third->formatted_msg, third_msg);

  // The messages follow each other in memory in the order of their events
  REQUIRE_EQ(third->formatted_msg.data(), first->formatted_msg.data() + first_msg.size());
  REQUIRE_EQ(first->formatted_msg, first_msg);

  // Once every event is popped the memory of the messages is used again
  char const* const first_msg_data = first->formatted_msg.data();
  bte.pop_front();
  bte.pop_front();
  bte.pop_front();
  REQUIRE(bte.empty());

  TransitEvent* fourth = bte.back();
  bte.back_message().append(third_msg.data(), third_msg.data() + third_msg.size());
  bte.push_back();
  REQUIRE_EQ(fourth->formatted_msg, third_msg);
  REQUIRE_EQ(fourth->formatted_msg.data(), first_msg_data);

  bte.pop_front();
  REQUIRE(bte.empty());
}

/***/
TEST_CASE("transit_event_buffer_after_front")
{
  TransitEventBuffer bte{4};
  REQUIRE_FALSE(bte.after_front());

  // A single event has no event after it
  TransitEvent* te = bte.back();
  te->timestamp = 0;
  bte.push_back();
  REQUIRE_FALSE(bte.after_front());

  for (size_t i = 1; i < 4; ++i)
  {
    te = bte.back();
    te->timestamp = i;
    bte.push_back();

    // It is the second event, however many follow it
    REQUIRE_EQ(bte.after_front()->timestamp, 1);
  }

  bte.pop_front();
  REQUIRE_EQ(bte.after_front()->timestamp, 2);

  // Move the front to the last slot, so that the event after it wraps around to the first slot
  bte.pop_front();
  bte.pop_front();

  REQUIRE_EQ(bte.front()->timestamp, 3);
  REQUIRE_FALSE(bte.after_front());

  te = bte.back();
  te->timestamp = 4;
  bte.push_back();

  REQUIRE_EQ(bte.capacity(), 4);
  REQUIRE_EQ(bte.after_front()->timestamp, 4);

  bte.pop_front();
  REQUIRE_EQ(bte.front()->timestamp, 4);
  REQUIRE_FALSE(bte.after_front());
}

TEST_SUITE_END();

#pragma once

#include <cstddef>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

/**
 * The arguments of the throughput benchmarks that log many statements. Random values, so that no
 * output format gains from their pattern, but the same in every run and on every platform.
 */
struct RandomArguments
{
  std::string text;          // 1 to 32 letters
  uint64_t unsigned_integer; // any number of bits, so as many small values as large ones
  int64_t signed_integer;    // the same, half of them negative
  double number;             // half are decimals such as 101.37, half use all their digits
  uint32_t small_integer;    // any number of bits
  char letter;
};

/**
 * A prime number, so that a statement seldom has the same arguments again
 */
static constexpr size_t random_argument_sets = 1021;

/**
 * Each argument of a statement has its own values: args[0] is for the first one and args[4] for the fifth
 */
inline RandomArguments const* get_random_arguments(std::vector<RandomArguments> const& arguments, size_t iteration)
{
  return &arguments[(iteration % random_argument_sets) * 5];
}

inline std::vector<RandomArguments> make_random_arguments()
{
  // Without the distributions of <random>, whose values depend on the standard library
  std::mt19937_64 random;
  std::vector<RandomArguments> arguments(random_argument_sets * 5);

  for (RandomArguments& args : arguments)
  {
    args.text.resize(1 + random() % 32);
    for (char& letter : args.text)
    {
      letter = static_cast<char>('a' + random() % 26);
    }

    args.unsigned_integer = random();
    args.unsigned_integer >>= random() % 64;

    args.signed_integer = static_cast<int64_t>(random());
    args.signed_integer /= int64_t{1} << (random() % 63);

    args.small_integer = static_cast<uint32_t>(random() >> 32);
    args.small_integer >>= random() % 32;

    bool const is_decimal = random() % 2 == 0;
    args.number = is_decimal ? static_cast<double>(random() % 1'000'000) / 100
                             : static_cast<double>(random() >> 11) / 1e12;

    args.letter = static_cast<char>('A' + random() % 26);
  }

  return arguments;
}

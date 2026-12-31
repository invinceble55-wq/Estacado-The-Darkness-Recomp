// Shared title imports. Use the including host unit for tracing and status constants.
// Xbox 360 performance-counter frequency is fixed at 50 MHz. This matches the
// behavior in Xenia's xboxkrnl_threading implementation and returns the value
// through the guest ABI's r3 register.
PPC_FUNC(__imp__KeQueryPerformanceFrequency) {
    ctx.r3.u64 = 50'000'000u;
#ifdef _WIN32
    uint64_t ordinal = 0;
    if (ShouldTraceHotPath(performanceFrequencyTraceCount, ordinal)) {
        std::cout << "IMPORT_CALL name=__imp__KeQueryPerformanceFrequency"
                     " result=50000000 ordinal="
                  << ordinal << '\n';
    }
#endif
}

// Xbox KeQuerySystemTime follows the NT LARGE_INTEGER contract: r3 points to
// an eight-byte count of 100-nanosecond intervals since 1601-01-01 UTC.
PPC_FUNC(__imp__KeQuerySystemTime) {
#ifdef _WIN32
    RuntimeTraceImport("KeQuerySystemTime", ctx);
#endif
    const uint32_t output = ctx.r3.u32;
    constexpr uint64_t kWindowsToUnixEpochTicks = 11644473600ULL * 10'000'000ULL;
    const uint64_t unixTicks = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count() / 100);
    const uint64_t systemTime = kWindowsToUnixEpochTicks + unixTicks;
    if (output) PPC_STORE_U64(output, systemTime);
    static std::atomic<uint64_t> traceCount{};
    const uint64_t ordinal = traceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (ordinal <= 16 || (ordinal & 0xFFu) == 0) {
        std::cout << "IMPORT_CALL name=__imp__KeQuerySystemTime output=0x" << std::hex << output
                  << " value=0x" << systemTime << std::dec << " ordinal=" << ordinal << '\n';
    }
}

// NT TIME_FIELDS is eight signed 16-bit fields in this order: year, month,
// day, hour, minute, second, millisecond, weekday (Sunday == 0). The guest
// representation is big-endian, while the input is a 100-nanosecond FILETIME.
PPC_FUNC(__imp__RtlTimeToTimeFields) {
#ifdef _WIN32
    RuntimeTraceImport("RtlTimeToTimeFields", ctx);
#endif
    const uint32_t input = ctx.r3.u32;
    const uint32_t output = ctx.r4.u32;
    if (!input || !output) return;

    constexpr uint64_t kTicksPerMillisecond = 10'000;
    constexpr uint64_t kMillisecondsPerDay = 86'400'000;
    constexpr int64_t kDays1601To1970 = 134'774;
    const uint64_t totalMilliseconds = PPC_LOAD_U64(input) / kTicksPerMillisecond;
    const int64_t daysSince1601 = static_cast<int64_t>(totalMilliseconds / kMillisecondsPerDay);
    uint64_t dayMilliseconds = totalMilliseconds % kMillisecondsPerDay;

    // Howard Hinnant's proleptic-Gregorian civil_from_days conversion, with
    // its input shifted from FILETIME's 1601 epoch to the Unix 1970 epoch.
    int64_t z = daysSince1601 - kDays1601To1970 + 719'468;
    const int64_t era = (z >= 0 ? z : z - 146'096) / 146'097;
    const uint32_t dayOfEra = static_cast<uint32_t>(z - era * 146'097);
    const uint32_t yearOfEra =
        (dayOfEra - dayOfEra / 1'460 + dayOfEra / 36'524 - dayOfEra / 146'096) / 365;
    int32_t year = static_cast<int32_t>(yearOfEra) + static_cast<int32_t>(era * 400);
    const uint32_t dayOfYear =
        dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    const uint32_t monthPrime = (5 * dayOfYear + 2) / 153;
    const uint32_t day = dayOfYear - (153 * monthPrime + 2) / 5 + 1;
    const int32_t month = static_cast<int32_t>(monthPrime) + (monthPrime < 10 ? 3 : -9);
    year += month <= 2;

    const uint16_t hour = static_cast<uint16_t>(dayMilliseconds / 3'600'000);
    dayMilliseconds %= 3'600'000;
    const uint16_t minute = static_cast<uint16_t>(dayMilliseconds / 60'000);
    dayMilliseconds %= 60'000;
    const uint16_t second = static_cast<uint16_t>(dayMilliseconds / 1'000);
    const uint16_t millisecond = static_cast<uint16_t>(dayMilliseconds % 1'000);
    const uint16_t weekday = static_cast<uint16_t>((daysSince1601 + 1) % 7);

    PPC_STORE_U16(output + 0, static_cast<uint16_t>(year));
    PPC_STORE_U16(output + 2, static_cast<uint16_t>(month));
    PPC_STORE_U16(output + 4, static_cast<uint16_t>(day));
    PPC_STORE_U16(output + 6, hour);
    PPC_STORE_U16(output + 8, minute);
    PPC_STORE_U16(output + 10, second);
    PPC_STORE_U16(output + 12, millisecond);
    PPC_STORE_U16(output + 14, weekday);
    static std::atomic<uint64_t> traceCount{};
    const uint64_t ordinal = traceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (ordinal <= 16 || (ordinal & 0xFFu) == 0) {
        std::cout << "IMPORT_CALL name=__imp__RtlTimeToTimeFields input=0x" << std::hex << input
                  << " output=0x" << output << std::dec << " value=" << year << '-' << month << '-'
                  << day << 'T' << hour << ':' << minute << ':' << second << '.' << millisecond
                  << " weekday=" << weekday << " ordinal=" << ordinal << '\n';
    }
}

// Inverse of RtlTimeToTimeFields: validate the big-endian NT TIME_FIELDS
// record and return a 100-nanosecond FILETIME count since 1601-01-01 UTC.
// Weekday is descriptive only and is intentionally ignored by the kernel
// conversion contract. The output is left untouched when validation fails.
PPC_FUNC(__imp__RtlTimeFieldsToTime) {
#ifdef _WIN32
    RuntimeTraceImport("RtlTimeFieldsToTime", ctx);
#endif
    const uint32_t input = ctx.r3.u32;
    const uint32_t output = ctx.r4.u32;
    if (!input || !output || input > UINT32_MAX - 16u || output > UINT32_MAX - 8u) {
        ctx.r3.u64 = 0;
        return;
    }

    const uint32_t year = PPC_LOAD_U16(input + 0);
    const uint32_t month = PPC_LOAD_U16(input + 2);
    const uint32_t day = PPC_LOAD_U16(input + 4);
    const uint32_t hour = PPC_LOAD_U16(input + 6);
    const uint32_t minute = PPC_LOAD_U16(input + 8);
    const uint32_t second = PPC_LOAD_U16(input + 10);
    const uint32_t millisecond = PPC_LOAD_U16(input + 12);
    const bool leap = (year % 4u == 0u) &&
                      ((year % 100u != 0u) || (year % 400u == 0u));
    constexpr uint8_t kMonthDays[12] =
        {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const uint32_t maximumDay = month >= 1u && month <= 12u
        ? uint32_t(kMonthDays[month - 1u]) + (month == 2u && leap ? 1u : 0u)
        : 0u;
    if (year < 1601u || !maximumDay || day < 1u || day > maximumDay ||
        hour > 23u || minute > 59u || second > 59u || millisecond > 999u) {
        ctx.r3.u64 = 0;
        return;
    }

    // Howard Hinnant's proleptic-Gregorian days_from_civil conversion.
    // Convert its Unix-epoch result to FILETIME's 1601 epoch and reject
    // values that cannot be represented by the unsigned 64-bit tick count.
    int64_t adjustedYear = static_cast<int64_t>(year) - (month <= 2u ? 1 : 0);
    const int64_t era = (adjustedYear >= 0 ? adjustedYear : adjustedYear - 399) / 400;
    const uint32_t yearOfEra =
        static_cast<uint32_t>(adjustedYear - era * 400);
    const uint32_t monthPrime = month > 2u ? month - 3u : month + 9u;
    const uint32_t dayOfYear = (153u * monthPrime + 2u) / 5u + day - 1u;
    const uint32_t dayOfEra =
        yearOfEra * 365u + yearOfEra / 4u - yearOfEra / 100u + dayOfYear;
    constexpr int64_t kDays1601To1970 = 134'774;
    const int64_t daysSince1970 = era * 146'097 + dayOfEra - 719'468;
    const int64_t daysSince1601 = daysSince1970 + kDays1601To1970;
    constexpr uint64_t kMillisecondsPerDay = 86'400'000;
    constexpr uint64_t kTicksPerMillisecond = 10'000;
    if (daysSince1601 < 0 ||
        static_cast<uint64_t>(daysSince1601) >
            (UINT64_MAX / kTicksPerMillisecond) / kMillisecondsPerDay) {
        ctx.r3.u64 = 0;
        return;
    }
    const uint64_t dayMilliseconds =
        uint64_t(hour) * 3'600'000u + uint64_t(minute) * 60'000u +
        uint64_t(second) * 1'000u + millisecond;
    const uint64_t totalMilliseconds =
        static_cast<uint64_t>(daysSince1601) * kMillisecondsPerDay + dayMilliseconds;
    if (totalMilliseconds > UINT64_MAX / kTicksPerMillisecond) {
        ctx.r3.u64 = 0;
        return;
    }
    const uint64_t result = totalMilliseconds * kTicksPerMillisecond;
    PPC_STORE_U64(output, result);
    ctx.r3.u64 = 1;

    static std::atomic<uint64_t> traceCount{};
    const uint64_t ordinal = traceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (ordinal <= 16 || (ordinal & 0xFFu) == 0) {
        std::cout << "IMPORT_CALL name=__imp__RtlTimeFieldsToTime input=0x" << std::hex
                  << input << " output=0x" << output << " result=0x" << result << std::dec
                  << " value=" << year << '-' << month << '-' << day << 'T' << hour << ':'
                  << minute << ':' << second << '.' << millisecond
                  << " ordinal=" << ordinal << '\n';
    }
}

// RtlFillMemoryUlong writes a big-endian 32-bit pattern to every complete
// ULONG in the destination range. The Xbox contract requires both destination
// and length to be ULONG-aligned; reject a violated precondition instead of
// silently truncating a future caller. Use PPC_STORE so physical-memory writes
// continue to participate in the runtime's shared CPU/GPU invalidation path.
PPC_FUNC(__imp__RtlFillMemoryUlong) {
#ifdef _WIN32
    RuntimeTraceImport("RtlFillMemoryUlong", ctx);
#endif
    const uint32_t destination = ctx.r3.u32;
    const uint32_t length = ctx.r4.u32;
    const uint32_t pattern = ctx.r5.u32;
    if ((destination & 3u) || (length & 3u) ||
        (length && (!destination || destination > UINT32_MAX - length))) {
        throw std::runtime_error("RtlFillMemoryUlong reached an invalid ULONG range");
    }
    for (uint32_t offset = 0; offset < length; offset += sizeof(uint32_t)) {
        PPC_STORE_U32(destination + offset, pattern);
    }
    std::cout << "IMPORT_CALL name=__imp__RtlFillMemoryUlong destination=0x"
              << std::hex << destination << " bytes=0x" << length << " pattern=0x"
              << pattern << std::dec << " words=" << (length / sizeof(uint32_t)) << '\n';
}

PPC_FUNC(__imp__RtlLowerChar) {
    const uint8_t value = ctx.r3.u8;
    ctx.r3.u64 = (value >= 'A' && value <= 'Z') ? value + ('a' - 'A') : value;
}

// Verified against the local Xbox kernel implementation: X_ANSI_STRING is
// big-endian { uint16 length, uint16 maximum_length, uint32 buffer }. The
// source is retained as a guest address; no host allocation is performed.
PPC_FUNC(__imp__RtlInitAnsiString) {
    const uint32_t destination = ctx.r3.u32;
    const uint32_t source = ctx.r4.u32;
    if (!destination) return;
    uint16_t length{};
    if (source) {
        const auto* terminator = static_cast<const uint8_t*>(std::memchr(base + source, 0, UINT16_MAX));
        length = terminator ? static_cast<uint16_t>(terminator - (base + source)) : UINT16_MAX;
        PPC_STORE_U16(destination, length);
        PPC_STORE_U16(destination + 2, static_cast<uint16_t>(length + 1));
    } else {
        PPC_STORE_U16(destination, 0);
        PPC_STORE_U16(destination + 2, 0);
    }
    PPC_STORE_U32(destination + 4, source);
    if (kCompletedHotPathDiagnosticsEnabled) {
        std::cout << "IMPORT_CALL name=__imp__RtlInitAnsiString destination=0x" << std::hex
                  << destination << " source=0x" << source << " length=" << std::dec << length;
        if (source)
            std::cout << " value="
                      << std::string(reinterpret_cast<const char*>(base + source), length);
        std::cout << '\n';
    }
}

// Verified against the pinned ReXGlue Xbox-kernel implementation:
// X_UNICODE_STRING uses the same big-endian descriptor layout as
// X_ANSI_STRING, but its lengths are byte counts for UTF-16 code units. The
// source remains guest-owned and no allocation or conversion is performed.
PPC_FUNC(__imp__RtlInitUnicodeString) {
    const uint32_t destination = ctx.r3.u32;
    const uint32_t source = ctx.r4.u32;
    if (!destination) return;

    uint16_t length{};
    uint16_t maximumLength{};
    if (source) {
        constexpr uint32_t kMaximumCharacters = (UINT16_MAX - 1u) / 2u;
        uint32_t characters{};
        while (characters < kMaximumCharacters &&
               PPC_LOAD_U16(source + characters * 2u) != 0) {
            ++characters;
        }
        if (characters == kMaximumCharacters &&
            PPC_LOAD_U16(source + characters * 2u) != 0) {
            throw std::runtime_error("RtlInitUnicodeString reached an unterminated or oversized guest string");
        }
        length = static_cast<uint16_t>(characters * 2u);
        maximumLength = static_cast<uint16_t>(length + 2u);
    }

    PPC_STORE_U16(destination, length);
    PPC_STORE_U16(destination + 2, maximumLength);
    PPC_STORE_U32(destination + 4, source);
}

// The pinned kernel contract widens each input byte directly into one
// big-endian UTF-16 code unit, copies only complete destination code units,
// optionally reports the byte count written, and returns STATUS_SUCCESS. It
// does not append a terminator.
PPC_FUNC(__imp__RtlMultiByteToUnicodeN) {
    const uint32_t destination = ctx.r3.u32;
    const uint32_t destinationLength = ctx.r4.u32;
    const uint32_t written = ctx.r5.u32;
    const uint32_t source = ctx.r6.u32;
    const uint32_t sourceLength = ctx.r7.u32;
    const uint32_t copyLength = std::min(destinationLength >> 1, sourceLength);

    if ((copyLength && (!destination || !source)) ||
        (copyLength &&
         (static_cast<uint64_t>(destination) + copyLength * 2u > UINT32_MAX + uint64_t{1} ||
          static_cast<uint64_t>(source) + copyLength > UINT32_MAX + uint64_t{1})) ||
        (written && static_cast<uint64_t>(written) + sizeof(uint32_t) > UINT32_MAX + uint64_t{1})) {
        throw std::runtime_error("RtlMultiByteToUnicodeN received an invalid guest range");
    }

    for (uint32_t i = 0; i < copyLength; ++i) {
        PPC_STORE_U16(destination + i * 2u, PPC_LOAD_U8(source + i));
    }
    if (written) PPC_STORE_U32(written, copyLength * 2u);
    ctx.r3.u64 = kStatusSuccess;
}

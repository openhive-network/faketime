# Test suite for timer_settime() with TIMER_ABSTIME and past time values
#
# This tests the fix by Bartek Wrona for a bug where timer_settime() with
# TIMER_ABSTIME and a time value less than current time would hang when
# libfaketime speedup was enabled.
#
# The timer should fire immediately when set to a past time, regardless
# of faketime settings.

PLATFORM=$(platform)

run()
{
    # Skip on non-Linux platforms (timer_settime may not be available)
    if [ "$PLATFORM" != "linuxlike" ]; then
        echo "Skipping timer_settime tests on non-Linux platform"
        return 0
    fi

    # Get the directory where this script is located
    local script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
    local test_dir="$(dirname "$script_dir")"
    local test_prog="$test_dir/test_timer_settime_absolute_past"

    # Build the test if not already built
    if [ ! -x "$test_prog" ]; then
        echo "Building test_timer_settime_absolute_past..."
        (cd "$test_dir" && make test_timer_settime_absolute_past) || {
            echo "Failed to build test program"
            return 1
        }
    fi

    # Test 1: Without faketime (baseline - should always work)
    echo "Test 1: timer_settime ABSTIME past without faketime"
    run_testcase "$test_prog"

    # Test 2: With faketime but no speedup
    echo "Test 2: timer_settime ABSTIME past with faketime (no speedup)"
    run_testcase fakecmd "@2020-01-01 00:00:00" "$test_prog"

    # Test 3: With faketime and 2x speedup (this used to trigger the bug)
    echo "Test 3: timer_settime ABSTIME past with faketime x2 speedup"
    run_testcase fakecmd "@2020-01-01 00:00:00 x2" "$test_prog"

    # Test 4: With faketime and 10x speedup (more aggressive)
    echo "Test 4: timer_settime ABSTIME past with faketime x10 speedup"
    run_testcase fakecmd "@2020-01-01 00:00:00 x10" "$test_prog"

    # Test 5: With faketime and 100x speedup (extreme)
    echo "Test 5: timer_settime ABSTIME past with faketime x100 speedup"
    run_testcase fakecmd "@2020-01-01 00:00:00 x100" "$test_prog"

    # Test 6: With faketime offset and speedup
    echo "Test 6: timer_settime ABSTIME past with faketime +1y x10"
    run_testcase fakecmd "+1y x10" "$test_prog"

    return 0
}

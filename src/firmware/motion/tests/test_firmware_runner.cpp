#include "app/firmware_runner.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace
{
    enum class CallId : std::uint8_t
    {
        InitSystem,
        IdleWait,
        Start,
    };

    struct CallLog
    {
        std::array<CallId, 8U> calls{};
        std::size_t count{ 0U };

        void append(CallId callId) noexcept
        {
            if (count < calls.size()) {
                calls[count] = callId;
                ++count;
            }
        }
    };

    class FakeSystemHal
    {
      public:
        explicit FakeSystemHal(CallLog& callLog) noexcept
          : m_callLog{ &callLog }
        {
        }

        void initSystem() noexcept { m_callLog->append(CallId::InitSystem); }

        void idleWait() noexcept { m_callLog->append(CallId::IdleWait); }

      private:
        CallLog* m_callLog;
    };

    class FakeHalBundle
    {
      public:
        explicit FakeHalBundle(CallLog& callLog) noexcept
          : m_system{ callLog }
        {
        }

        [[nodiscard]] FakeSystemHal& system() noexcept { return m_system; }

        [[nodiscard]] const FakeSystemHal& system() const noexcept { return m_system; }

      private:
        FakeSystemHal m_system;
    };

    class FakeOsalScheduler
    {
      public:
        explicit FakeOsalScheduler(CallLog& callLog) noexcept
          : m_callLog{ &callLog }
        {
        }

        void start() noexcept { m_callLog->append(CallId::Start); }

        [[nodiscard]] std::uint32_t tickCountMs() const noexcept { return m_tickCountMs; }

        void setTickCountMs(std::uint32_t tickCountMs) noexcept { m_tickCountMs = tickCountMs; }

      private:
        CallLog* m_callLog;
        std::uint32_t m_tickCountMs{ 0U };
    };

    class FakeOsalBundle
    {
      public:
        explicit FakeOsalBundle(CallLog& callLog) noexcept
          : m_scheduler{ callLog }
        {
        }

        [[nodiscard]] FakeOsalScheduler& scheduler() noexcept { return m_scheduler; }

        [[nodiscard]] const FakeOsalScheduler& scheduler() const noexcept { return m_scheduler; }

      private:
        FakeOsalScheduler m_scheduler;
    };

    static_assert(svx::stm32::hal::SystemHal<FakeSystemHal>);
    static_assert(svx::stm32::hal::HalBundle<FakeHalBundle>);
    static_assert(svx::stm32::osal::OsalScheduler<FakeOsalScheduler>);
    static_assert(svx::stm32::osal::OsalBundle<FakeOsalBundle>);

    class MissingSystemMethods
    {
      public:
        void idleWait() noexcept {}
    };

    class MissingSchedulerMethods
    {
      public:
        void start() noexcept {}
    };

    class SystemByValueHalBundle
    {
      public:
        [[nodiscard]] FakeSystemHal system() noexcept;

      private:
        FakeSystemHal m_system;
    };

    class ConstSystemHalBundle
    {
      public:
        [[nodiscard]] const FakeSystemHal& system() noexcept;

      private:
        FakeSystemHal m_system;
    };

    class MissingHalNoexcept
    {
      public:
        void initSystem() {}

        void idleWait() {}
    };

    class MissingHalBundleNoexcept
    {
      public:
        [[nodiscard]] FakeSystemHal& system();

      private:
        FakeSystemHal m_system;
    };

    class SchedulerByValueBundle
    {
      public:
        [[nodiscard]] FakeOsalScheduler scheduler() noexcept;

      private:
        FakeOsalScheduler m_scheduler;
    };

    class ConstSchedulerBundle
    {
      public:
        [[nodiscard]] const FakeOsalScheduler& scheduler() noexcept;

      private:
        FakeOsalScheduler m_scheduler;
    };

    class MissingSchedulerNoexcept
    {
      public:
        void start() {}

        [[nodiscard]] static std::uint32_t tickCountMs() { return 0U; }
    };

    class MissingOsalBundleNoexcept
    {
      public:
        [[nodiscard]] FakeOsalScheduler& scheduler();

      private:
        FakeOsalScheduler m_scheduler;
    };

    static_assert(!svx::stm32::hal::SystemHal<MissingSystemMethods>);
    static_assert(!svx::stm32::hal::SystemHal<MissingHalNoexcept>);
    static_assert(!svx::stm32::hal::HalBundle<SystemByValueHalBundle>);
    static_assert(!svx::stm32::hal::HalBundle<ConstSystemHalBundle>);
    static_assert(!svx::stm32::hal::HalBundle<MissingHalBundleNoexcept>);

    static_assert(!svx::stm32::osal::OsalScheduler<MissingSchedulerMethods>);
    static_assert(!svx::stm32::osal::OsalScheduler<MissingSchedulerNoexcept>);
    static_assert(!svx::stm32::osal::OsalBundle<SchedulerByValueBundle>);
    static_assert(!svx::stm32::osal::OsalBundle<ConstSchedulerBundle>);
    static_assert(!svx::stm32::osal::OsalBundle<MissingOsalBundleNoexcept>);
} // namespace

TEST(FirmwareRunnerConcepts, ValidFakesSatisfyStackBasedContracts) { SUCCEED(); }

TEST(FirmwareRunnerBehavior, RunUsesInitStartIdleOrder)
{
    CallLog callLog{};
    FakeHalBundle hal{ callLog };
    FakeOsalBundle osal{ callLog };
    svx::stm32::app::FirmwareRunner runner{ hal, osal };

    runner.run();

    ASSERT_EQ(callLog.count, 3U);
    EXPECT_EQ(callLog.calls[0U], CallId::InitSystem);
    EXPECT_EQ(callLog.calls[1U], CallId::Start);
    EXPECT_EQ(callLog.calls[2U], CallId::IdleWait);
}

TEST(FirmwareRunnerBehavior, BootVersionMatchesFirmwareVersionAfterRun)
{
    CallLog callLog{};
    FakeHalBundle hal{ callLog };
    FakeOsalBundle osal{ callLog };
    svx::stm32::app::FirmwareRunner runner{ hal, osal };

    runner.run();

    EXPECT_EQ(runner.bootVersion().major, svx::stm32::app::firmwareVersion().major);
    EXPECT_EQ(runner.bootVersion().minor, svx::stm32::app::firmwareVersion().minor);
    EXPECT_EQ(runner.bootVersion().patch, svx::stm32::app::firmwareVersion().patch);
}

TEST(FirmwareRunnerBehavior, TickCountMsDelegatesToOsalScheduler)
{
    CallLog callLog{};
    FakeHalBundle hal{ callLog };
    FakeOsalBundle osal{ callLog };
    svx::stm32::app::FirmwareRunner runner{ hal, osal };
    constexpr std::uint32_t tickCount{ 123456U };

    osal.scheduler().setTickCountMs(tickCount);

    EXPECT_EQ(runner.tickCountMs(), tickCount);
}

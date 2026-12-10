#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

extern "C" {

extern const std::uint32_t DATA_LOAD_START[] asm("_sidata");
extern std::uint32_t dataStart[] asm("_sdata");
extern std::uint32_t dataEnd[] asm("_edata");
extern std::uint32_t bssStart[] asm("_sbss");
extern std::uint32_t bssEnd[] asm("_ebss");
extern std::uint32_t stackEnd[] asm("_estack");

void initializeRuntime() noexcept asm("__libc_init_array");
int main();
void Reset_Handler() noexcept;
void Default_Handler() noexcept;
void NMI_Handler() noexcept;
void HardFault_Handler() noexcept;
void MemManage_Handler() noexcept;
void BusFault_Handler() noexcept;
void UsageFault_Handler() noexcept;
void SVC_Handler() noexcept;
void DebugMon_Handler() noexcept;
void PendSV_Handler() noexcept;
void SysTick_Handler() noexcept;
void SystemInit() noexcept;
void initSection() noexcept asm("_init");

} // extern "C"

namespace
{

    using InterruptHandler = void (*)() noexcept;

    template<std::size_t... Indices>
    [[nodiscard]] constexpr std::array<InterruptHandler, sizeof...(Indices)> defaultExternalInterrupts(
      std::index_sequence<Indices...> indices) noexcept
    {
        static_cast<void>(indices);
        return { (static_cast<void>(Indices), Default_Handler)... };
    }

    constexpr std::size_t EXTERNAL_IRQ_COUNT{ 102U };

    struct VectorTable final
    {
        std::uint32_t* initialStackPointer{ nullptr };
        InterruptHandler reset{ nullptr };
        InterruptHandler nmi{ nullptr };
        InterruptHandler hardFault{ nullptr };
        InterruptHandler memoryManagementFault{ nullptr };
        InterruptHandler busFault{ nullptr };
        InterruptHandler usageFault{ nullptr };
        InterruptHandler reserved1{ nullptr };
        InterruptHandler reserved2{ nullptr };
        InterruptHandler reserved3{ nullptr };
        InterruptHandler reserved4{ nullptr };
        InterruptHandler supervisorCall{ nullptr };
        InterruptHandler debugMonitor{ nullptr };
        InterruptHandler reserved5{ nullptr };
        InterruptHandler pendSv{ nullptr };
        InterruptHandler sysTick{ nullptr };
        std::array<InterruptHandler, EXTERNAL_IRQ_COUNT> externalIrqs{ defaultExternalInterrupts(
          std::make_index_sequence<EXTERNAL_IRQ_COUNT>{}) };
    };

    constexpr std::size_t CORE_VECTOR_COUNT{ 16U };
    constexpr auto K_VECTOR_TABLE_SIZE{ (CORE_VECTOR_COUNT + EXTERNAL_IRQ_COUNT) * sizeof(InterruptHandler) };

    extern "C" [[gnu::section(".isr_vector"), gnu::used]] const VectorTable ISR_VECTOR{
        .initialStackPointer = &stackEnd[0],
        .reset = Reset_Handler,
        .nmi = NMI_Handler,
        .hardFault = HardFault_Handler,
        .memoryManagementFault = MemManage_Handler,
        .busFault = BusFault_Handler,
        .usageFault = UsageFault_Handler,
        .reserved1 = Default_Handler,
        .reserved2 = Default_Handler,
        .reserved3 = Default_Handler,
        .reserved4 = Default_Handler,
        .supervisorCall = SVC_Handler,
        .debugMonitor = DebugMon_Handler,
        .reserved5 = Default_Handler,
        .pendSv = PendSV_Handler,
        .sysTick = SysTick_Handler,
    };

    static_assert(sizeof(ISR_VECTOR) == K_VECTOR_TABLE_SIZE,
                  "STM32G431 vector table must contain 16 core and 102 external entries");

} // namespace

extern "C" {

void Default_Handler() noexcept
{
    for (;;) {
        __asm volatile("wfi");
    }
}

void NMI_Handler() noexcept { Default_Handler(); }

void HardFault_Handler() noexcept { Default_Handler(); }

void MemManage_Handler() noexcept { Default_Handler(); }

void BusFault_Handler() noexcept { Default_Handler(); }

void UsageFault_Handler() noexcept { Default_Handler(); }

void SVC_Handler() noexcept { Default_Handler(); }

void DebugMon_Handler() noexcept { Default_Handler(); }

void PendSV_Handler() noexcept { Default_Handler(); }

void SysTick_Handler() noexcept { Default_Handler(); }

void SystemInit() noexcept {}

void initSection() noexcept {}

void Reset_Handler() noexcept
{
    auto* const cpacr{ reinterpret_cast<volatile std::uint32_t*>(0xE000ED88U) };
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers) -- FPU bits.
    *cpacr |= 0x00F00000U;
    __asm volatile("dsb 0xF" ::: "memory");
    __asm volatile("isb 0xF" ::: "memory");

    const auto* source{ &DATA_LOAD_START[0] };
    for (auto* destination{ &dataStart[0] }; destination < &dataEnd[0]; ++destination) {
        *destination = *source;
        ++source;
    }

    for (auto* destination{ &bssStart[0] }; destination < &bssEnd[0]; ++destination) {
        *destination = 0U;
    }

    SystemInit();
    initializeRuntime();
    static_cast<void>(main());
    Default_Handler();
}

} // extern "C"

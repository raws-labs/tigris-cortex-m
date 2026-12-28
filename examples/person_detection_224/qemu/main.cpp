#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "photos.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/schema/schema_generated.h"

extern "C" {
extern const uint8_t g_model[];
extern uint8_t __arena_start[], __arena_end[];
extern uint32_t __data_start[], __data_end[], __data_load[], __bss_start[], __bss_end[], __stack[];
void __libc_init_array();
void initialise_monitor_handles();
// What the C++ library and TensorFlow Lite Micro expect from the platform.
void* __dso_handle;
void _init() {}
void _fini() {}
void DebugLog(const char* format, va_list args) { vprintf(format, args); }
}

constexpr int kPersonIndex = 1;

int main() {
  printf("\n%s\n", MODEL_NAME);
  static tflite::MicroMutableOpResolver<10> op_resolver;
  op_resolver.AddAdd();
  op_resolver.AddConcatenation();
  op_resolver.AddConv2D();
  op_resolver.AddDepthwiseConv2D();
  op_resolver.AddFullyConnected();
  op_resolver.AddMean();
  op_resolver.AddPad();
  op_resolver.AddQuantize();
  op_resolver.AddSlice();
  op_resolver.AddSoftmax();

  const size_t arena_size = __arena_end - __arena_start;
  static tflite::MicroInterpreter interpreter(
      tflite::GetModel(g_model), op_resolver, __arena_start, arena_size);
  if (interpreter.AllocateTensors() != kTfLiteOk) {
    printf("AllocateTensors() failed\n");
    return 1;
  }
  printf("Tensor arena: %u of %u bytes used\n",
         static_cast<unsigned>(interpreter.arena_used_bytes()),
         static_cast<unsigned>(arena_size));

  int correct = 0;
  for (int i = 0; i < kPhotoCount; ++i) {
    WriteInput(g_photos + i * kPhotoBytes, interpreter.input(0)->data.uint8);
    if (interpreter.Invoke() != kTfLiteOk) {
      printf("Invoke() failed\n");
      return 1;
    }
    const uint8_t* scores = interpreter.output(0)->data.uint8;
    const bool person = scores[kPersonIndex] > scores[1 - kPersonIndex];
    const bool right = person == (i < kPersonPhotoCount);
    correct += right;
    printf("%-16s %-9s  scores %3d %3d  %s\n", kPhotoNames[i],
           person ? "person" : "no person", scores[0], scores[1],
           right ? "right" : "wrong");
  }
  printf("%d of %d photos right\n", correct, kPhotoCount);
  return 0;
}

extern "C" [[noreturn]] void Reset_Handler() {
  *reinterpret_cast<volatile uint32_t*>(0xE000ED88) |= 0xF << 20;  // FPU on
  __asm volatile("dsb\nisb");
  for (uint32_t *to = __data_start, *from = __data_load; to < __data_end;) *to++ = *from++;
  for (uint32_t* to = __bss_start; to < __bss_end;) *to++ = 0;
  initialise_monitor_handles();
  __libc_init_array();
  exit(main());
}

extern "C" [[noreturn]] void Fault_Handler() {
  printf("fault\n");
  exit(1);
}

extern "C" __attribute__((section(".vectors"), used)) void* const vectors[] = {
    __stack,
    reinterpret_cast<void*>(Reset_Handler),
    reinterpret_cast<void*>(Fault_Handler),  // NMI
    reinterpret_cast<void*>(Fault_Handler),  // HardFault
};

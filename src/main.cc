// MobileNet v2 inference example using the IREE C runtime API.
//
// This example loads a pre-compiled MobileNet v2 VMFB module, feeds it a
// dummy input tensor, and prints the top-5 predicted class indices.
//
// The code is structured so that the HAL driver/device selection is isolated
// into a single function, making it straightforward to retarget to embedded
// platforms (e.g., swap local-task for local-sync or a bare-metal loader).

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <vector>

#include "iree/base/api.h"
#include "iree/hal/api.h"
#include "iree/hal/drivers/local_task/task_device.h"
#include "iree/hal/local/loaders/embedded_elf_loader.h"
#include "iree/modules/hal/module.h"
#include "iree/task/api.h"
#include "iree/vm/api.h"
#include "iree/vm/bytecode/module.h"

//===----------------------------------------------------------------------===//
// Helpers
//===----------------------------------------------------------------------===//

#define CHECK_STATUS(expr)                                                    \
  do {                                                                        \
    iree_status_t status_ = (expr);                                           \
    if (!iree_status_is_ok(status_)) {                                        \
      iree_status_fprint(stderr, status_);                                    \
      fprintf(stderr, "\n");                                                  \
      iree_status_free(status_);                                              \
      return EXIT_FAILURE;                                                    \
    }                                                                         \
  } while (0)

static iree_status_t load_file(const char* path, iree_allocator_t allocator,
                               iree_byte_span_t* out_data) {
  FILE* f = fopen(path, "rb");
  if (!f) {
    return iree_make_status(IREE_STATUS_NOT_FOUND, "failed to open '%s'",
                            path);
  }
  fseek(f, 0, SEEK_END);
  long len = ftell(f);
  fseek(f, 0, SEEK_SET);

  void* buf = NULL;
  iree_status_t status =
      iree_allocator_malloc(allocator, (iree_host_size_t)len, &buf);
  if (iree_status_is_ok(status)) {
    if (fread(buf, 1, len, f) != (size_t)len) {
      iree_allocator_free(allocator, buf);
      status =
          iree_make_status(IREE_STATUS_INTERNAL, "failed to read '%s'", path);
    }
  }
  fclose(f);

  out_data->data = (uint8_t*)buf;
  out_data->data_length = (iree_host_size_t)len;
  return status;
}

//===----------------------------------------------------------------------===//
// Device creation – edit this section when retargeting.
//===----------------------------------------------------------------------===//

// Creates a local-task CPU device.  For embedded targets you would replace this
// with a local-sync driver or a platform-specific HAL driver.
static iree_status_t create_device(iree_allocator_t host_allocator,
                                   iree_hal_device_t** out_device) {
  // Create the executable loader (embedded ELF).
  iree_hal_executable_loader_t* loader = NULL;
  IREE_RETURN_IF_ERROR(iree_hal_embedded_elf_loader_create(
      /*plugin_manager=*/NULL, host_allocator, &loader));

  // Create task executors from default flags.
  iree_task_executor_t* executors[8] = {NULL};
  iree_host_size_t executor_count = 0;
  iree_status_t status = iree_task_executors_create_from_flags(
      host_allocator, IREE_ARRAYSIZE(executors), executors, &executor_count);

  iree_string_view_t identifier = iree_make_cstring_view("local-task");

  // Create a heap allocator for device memory.
  iree_hal_allocator_t* device_allocator = NULL;
  if (iree_status_is_ok(status)) {
    status = iree_hal_allocator_create_heap(identifier, host_allocator,
                                            host_allocator, &device_allocator);
  }

  // Create the task device.
  iree_hal_task_device_params_t params;
  iree_hal_task_device_params_initialize(&params);
  if (iree_status_is_ok(status)) {
    status = iree_hal_task_device_create(
        identifier, &params, executor_count, executors,
        /*loader_count=*/1, &loader, device_allocator, host_allocator,
        out_device);
  }

  // Release local references (device retains what it needs).
  iree_hal_allocator_release(device_allocator);
  for (iree_host_size_t i = 0; i < executor_count; ++i) {
    iree_task_executor_release(executors[i]);
  }
  iree_hal_executable_loader_release(loader);
  return status;
}

//===----------------------------------------------------------------------===//
// Main
//===----------------------------------------------------------------------===//

int main(int argc, char** argv) {
  if (argc < 2) {
    fprintf(stderr, "Usage: %s <mobilenet.vmfb> [input_size]\n", argv[0]);
    return EXIT_FAILURE;
  }
  const char* vmfb_path = argv[1];

  // MobileNet v2 default: 1x224x224x3 float32 input.
  const int input_size = (argc >= 3) ? atoi(argv[2]) : 224;
  const iree_hal_dim_t input_shape[4] = {
      1, (iree_hal_dim_t)input_size, (iree_hal_dim_t)input_size, 3};
  const iree_host_size_t num_input_elements =
      1 * input_size * input_size * 3;

  // ---- VM instance --------------------------------------------------------
  iree_vm_instance_t* instance = NULL;
  CHECK_STATUS(iree_vm_instance_create(IREE_VM_TYPE_CAPACITY_DEFAULT,
                                       iree_allocator_system(), &instance));
  CHECK_STATUS(iree_hal_module_register_all_types(instance));

  // ---- HAL device ----------------------------------------------------------
  iree_hal_device_t* device = NULL;
  CHECK_STATUS(create_device(iree_allocator_system(), &device));

  // ---- Load the compiled model (.vmfb) ------------------------------------
  iree_byte_span_t vmfb_data = {NULL, 0};
  CHECK_STATUS(
      load_file(vmfb_path, iree_allocator_system(), &vmfb_data));

  iree_vm_module_t* bytecode_module = NULL;
  CHECK_STATUS(iree_vm_bytecode_module_create(
      instance, iree_const_byte_span_t{vmfb_data.data, vmfb_data.data_length},
      iree_allocator_system(),  // flatbuffer allocator – owns the data
      iree_allocator_system(), &bytecode_module));

  // ---- Create HAL module and context --------------------------------------
  iree_vm_module_t* hal_module = NULL;
  CHECK_STATUS(iree_hal_module_create(
      instance, /*device_count=*/1, &device,
      IREE_HAL_MODULE_FLAG_NONE, iree_hal_module_debug_sink_null(),
      iree_allocator_system(), &hal_module));

  iree_vm_module_t* modules[] = {hal_module, bytecode_module};
  iree_vm_context_t* context = NULL;
  CHECK_STATUS(iree_vm_context_create_with_modules(
      instance, IREE_VM_CONTEXT_FLAG_NONE, IREE_ARRAYSIZE(modules), modules,
      iree_allocator_system(), &context));

  // ---- Look up the entry function -----------------------------------------
  iree_vm_function_t main_function;
  CHECK_STATUS(iree_vm_context_resolve_function(
      context, iree_make_cstring_view("module.main"), &main_function));

  // ---- Prepare the input tensor -------------------------------------------
  // Fill with 0.5 as a simple test input (pixel values in [0,1]).
  std::vector<float> input_data(num_input_elements, 0.5f);

  iree_hal_buffer_params_t buffer_params = {};
  buffer_params.usage = IREE_HAL_BUFFER_USAGE_DEFAULT;
  buffer_params.type = IREE_HAL_MEMORY_TYPE_DEVICE_LOCAL;

  iree_hal_buffer_view_t* input_view = NULL;
  CHECK_STATUS(iree_hal_buffer_view_allocate_buffer_copy(
      device, iree_hal_device_allocator(device),
      IREE_ARRAYSIZE(input_shape), input_shape,
      IREE_HAL_ELEMENT_TYPE_FLOAT_32,
      IREE_HAL_ENCODING_TYPE_DENSE_ROW_MAJOR,
      buffer_params,
      iree_make_const_byte_span(input_data.data(),
                                input_data.size() * sizeof(float)),
      &input_view));

  // ---- Invoke -------------------------------------------------------------
  iree_vm_list_t* inputs = NULL;
  CHECK_STATUS(iree_vm_list_create(iree_vm_make_undefined_type_def(),
                                   /*initial_capacity=*/1,
                                   iree_allocator_system(), &inputs));
  iree_vm_ref_t input_ref = iree_hal_buffer_view_move_ref(input_view);
  CHECK_STATUS(iree_vm_list_push_ref_move(inputs, &input_ref));

  iree_vm_list_t* outputs = NULL;
  CHECK_STATUS(iree_vm_list_create(iree_vm_make_undefined_type_def(),
                                   /*initial_capacity=*/1,
                                   iree_allocator_system(), &outputs));

  fprintf(stdout, "Running MobileNet v2 inference...\n");
  CHECK_STATUS(iree_vm_invoke(context, main_function,
                              IREE_VM_INVOCATION_FLAG_NONE,
                              /*policy=*/NULL, inputs, outputs,
                              iree_allocator_system()));
  fprintf(stdout, "Inference complete.\n");

  // ---- Read results -------------------------------------------------------
  iree_hal_buffer_view_t* output_view =
      iree_vm_list_get_buffer_view_assign(outputs, 0);
  if (!output_view) {
    fprintf(stderr, "Error: no output buffer view returned.\n");
    return EXIT_FAILURE;
  }

  iree_host_size_t num_outputs =
      iree_hal_buffer_view_element_count(output_view);
  std::vector<float> output_data(num_outputs);
  CHECK_STATUS(iree_hal_device_transfer_d2h(
      device, iree_hal_buffer_view_buffer(output_view), /*source_offset=*/0,
      output_data.data(), output_data.size() * sizeof(float),
      IREE_HAL_TRANSFER_BUFFER_FLAG_DEFAULT, iree_infinite_timeout()));

  // Print top-5 class indices.
  std::vector<int> indices(num_outputs);
  std::iota(indices.begin(), indices.end(), 0);
  std::partial_sort(indices.begin(), indices.begin() + 5, indices.end(),
                    [&](int a, int b) {
                      return output_data[a] > output_data[b];
                    });

  fprintf(stdout, "\nTop-5 predictions:\n");
  for (int i = 0; i < 5 && i < (int)num_outputs; ++i) {
    fprintf(stdout, "  [%d] class=%d  score=%.6f\n", i + 1, indices[i],
            output_data[indices[i]]);
  }

  // ---- Cleanup ------------------------------------------------------------
  iree_vm_list_release(inputs);
  iree_vm_list_release(outputs);
  iree_vm_context_release(context);
  iree_vm_module_release(hal_module);
  iree_vm_module_release(bytecode_module);
  iree_hal_device_release(device);
  iree_vm_instance_release(instance);

  return EXIT_SUCCESS;
}

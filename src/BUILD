cc_binary(
    name = "mobilenet_inference",
    srcs = ["main.cc"],
    deps = [
        "@iree_core//runtime/src/iree/base",
        "@iree_core//runtime/src/iree/hal",
        "@iree_core//runtime/src/iree/hal/drivers/local_task:task_driver",
        "@iree_core//runtime/src/iree/hal/local/loaders:embedded_elf_loader",
        "@iree_core//runtime/src/iree/modules/hal",
        "@iree_core//runtime/src/iree/task:api",
        "@iree_core//runtime/src/iree/vm",
        "@iree_core//runtime/src/iree/vm/bytecode:module",
    ],
)

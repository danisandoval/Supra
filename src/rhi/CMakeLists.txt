# The Direct3D 12 RHI from Kamata (github.com/danisandoval/Kamata, src/rhi at b032b3ee, the owner's code; D0004 item 5): the one target
# that sees Direct3D 12. Left out: ray tracing (d3d12_accel.cpp and its interface), the vendor upscalers (FSR 2, DLSS:
# third-party code not fetched), the capability smoke test and the test hooks. Tracy and PIX markers are compiled out
# (KAMATA_TRACY / KAMATA_PIX are never defined here). third_party/PROVENANCE.md lists what came from where.
add_library(spe_rhi STATIC
  error.cpp
  retire_queue.cpp
  d3d12/d3d12_buffer.cpp
  d3d12/d3d12_caps.cpp
  d3d12/d3d12_commands.cpp
  d3d12/d3d12_copy_layout.cpp
  d3d12/d3d12_cpu_descriptors.cpp
  d3d12/d3d12_debug_sink.cpp
  d3d12/d3d12_descriptor_set.cpp
  d3d12/d3d12_device.cpp
  d3d12/d3d12_formats.cpp
  d3d12/d3d12_layout.cpp
  d3d12/d3d12_pipeline.cpp
  d3d12/d3d12_profiling.cpp
  d3d12/d3d12_queue.cpp
  d3d12/d3d12_removal.cpp
  d3d12/d3d12_resource_util.cpp
  d3d12/d3d12_root_sig.cpp
  d3d12/d3d12_scope_timer.cpp
  d3d12/d3d12_shader_heap.cpp
  d3d12/d3d12_state_tracker.cpp
  d3d12/d3d12_states.cpp
  d3d12/d3d12_swapchain.cpp
  d3d12/d3d12_texture.cpp
  d3d12/d3d12_timestamps.cpp
  present/swapchain.cpp)
spe_target(spe_rhi)
target_link_libraries(spe_rhi PRIVATE d3d12 dxgi dwmapi)

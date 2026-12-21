// rhi/d3d12/d3d12_debug_sink.h -- what the Direct3D 12 debug layer says, collected so that a test or a tool can read it. Private to rhi/d3d12/.
//
// With the debug layer on, the layer keeps its messages in the device's info queue and prints them to the debugger's output, which no test reads. The sink
// moves them out of the queue (drain), keeps the warnings for takeMessages(), and turns every error or corruption message into one rhi::Error at the
// next check(): the device calls check() after a submit and after a wait, so a GPU test that makes an invalid call fails there with the layer's own text.
//
// Which messages are not collected: the layer's information and message severities (the live-object chatter), filtered at the source so that the
// queue does not flood. No error message is ignored: a message id may be muted only with a written reason beside it, and none is.
//
// Threads: check and takeMessages are called from the submit thread only (gpu.h, Threads). The messages themselves may come from any thread's API call
// (pipelines and resources are made from other threads): the info queue is the API's and is thread-safe, and the sink reads it from a cursor and never
// clears it, so a message stored while another is being read is read at the next drain, never lost. An error that another thread's call caused is
// thrown by the next check on the submit thread. The queue's limit (100,000 messages) reached is itself reported as an error.
#pragma once

#include <vector>

#include "rhi/d3d12/d3d12_common.h"
#include "rhi/gpu.h"

namespace kamata::rhi::d3d12 {

class DebugSink
{
public:
    // A sink with no queue (DeviceOptions::debug is off, or the system has no debug layer): active() is false and everything below does nothing.
    DebugSink() = default;
    // `throwErrors` false (DeviceOptions::debugCollect): check() never throws; the errors are kept with the warnings for takeMessages().
    explicit DebugSink(ID3D12Device *device, bool throwErrors = true);

    bool active() const { return queue_ != nullptr; }

    // Throws rhi::Error (code kDebugLayerError) naming the first error or corruption message since the last call and how many there were; the
    // errors are consumed (they are in the exception), the warnings stay for takeMessages().
    void check();
    // Every message kept so far, warnings and errors, oldest first; the sink is empty afterwards. An error stored since the last check() is among
    // them and is NOT thrown (a caller that reports messages must count the errors: DebugMessage::error).
    std::vector<DebugMessage> takeMessages();

private:
    void drain();

    ComPtr<ID3D12InfoQueue> queue_;
    UINT64 cursor_ = 0;       // the next message of the queue to read
    bool throwErrors_ = true;
    UINT64 lostReported_ = 0; // the messages the queue's limit discarded that were reported already
    std::vector<DebugMessage> pending_;
};

} // namespace kamata::rhi::d3d12

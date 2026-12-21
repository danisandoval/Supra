// rhi/d3d12/d3d12_debug_sink.cpp -- the debug layer's messages, collected (see d3d12_debug_sink.h).
#include "rhi/d3d12/d3d12_debug_sink.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <string>
#include <utility>

namespace kamata::rhi::d3d12 {
namespace {

// More than any debug run stores; the queue is never cleared (see drain), so this is also the most one device keeps.
constexpr UINT64 kMessageLimit = 100000;

bool isError(D3D12_MESSAGE_SEVERITY s) { return s == D3D12_MESSAGE_SEVERITY_CORRUPTION || s == D3D12_MESSAGE_SEVERITY_ERROR; }

// One message of the queue: its text and whether it is an error, with the severity's name and the message id in front of the layer's own words.
DebugMessage readMessage(ID3D12InfoQueue *queue, UINT64 index)
{
    SIZE_T bytes = 0;
    queue->GetMessage(index, nullptr, &bytes);
    std::vector<char> storage(bytes);
    D3D12_MESSAGE *m = reinterpret_cast<D3D12_MESSAGE *>(storage.data());
    if (bytes < sizeof(D3D12_MESSAGE) || FAILED(queue->GetMessage(index, m, &bytes)))
        return {true, 0, "the debug layer's message could not be read"};
    const bool error = isError(m->Severity);
    const char *severity = m->Severity == D3D12_MESSAGE_SEVERITY_CORRUPTION ? "corruption" : error ? "error" : "warning";
    return {error, int(m->ID), std::string(severity) + " " + std::to_string(int(m->ID)) + ": " + m->pDescription};
}

} // namespace

DebugSink::DebugSink(ID3D12Device *device, bool throwErrors) : throwErrors_(throwErrors)
{
    if (FAILED(device->QueryInterface(IID_PPV_ARGS(&queue_)))) // there is no info queue unless the debug layer is on
        return;
    // Only warnings and worse are stored: the layer's information and message severities would flood the queue.
    D3D12_MESSAGE_SEVERITY denied[] = {D3D12_MESSAGE_SEVERITY_INFO, D3D12_MESSAGE_SEVERITY_MESSAGE};
    D3D12_INFO_QUEUE_FILTER filter{};
    filter.DenyList.NumSeverities = UINT(std::size(denied));
    filter.DenyList.pSeverityList = denied;
    GPU_CHECK(queue_->PushStorageFilter(&filter));
    GPU_CHECK(queue_->SetMessageCountLimit(kMessageLimit));
}

// Reads what was stored since the last drain, from a cursor. The queue is never cleared: a clear after the read would delete a message that another
// thread's API call stored in between (pipelines and resources are made from other threads), and that message may be the error.
void DebugSink::drain()
{
    if (!queue_)
        return;
    const UINT64 count = queue_->GetNumStoredMessages();
    for (; cursor_ < count; ++cursor_)
        pending_.push_back(readMessage(queue_.Get(), cursor_));
    const UINT64 lost = queue_->GetNumMessagesDiscardedByMessageCountLimit();
    if (lost > lostReported_) // the limit was reached: messages, possibly errors, were dropped
    {
        lostReported_ = lost;
        pending_.push_back({true, 0, "the debug layer's message limit was reached and messages were discarded"});
    }
}

void DebugSink::check()
{
    drain();
    if (!throwErrors_)
        return; // collecting: everything stays for takeMessages()
    const auto isErrorMessage = [](const DebugMessage &m) { return m.error; };
    const auto first = std::find_if(pending_.begin(), pending_.end(), isErrorMessage);
    if (first == pending_.end())
        return;
    const std::string text = first->text;
    const auto errors = std::count_if(pending_.begin(), pending_.end(), isErrorMessage);
    pending_.erase(std::remove_if(pending_.begin(), pending_.end(), isErrorMessage), pending_.end());
    char message[420];
    std::snprintf(message, sizeof message, "the debug layer: %lld error(s), the first is %.300s", static_cast<long long>(errors), text.c_str());
    fail(kDebugLayerError, message, __FILE__, __LINE__);
}

std::vector<DebugMessage> DebugSink::takeMessages()
{
    drain();
    return std::exchange(pending_, {});
}

} // namespace kamata::rhi::d3d12

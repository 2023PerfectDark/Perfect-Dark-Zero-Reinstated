// GPU-free harness. The adjacent Python runner injects production lifecycle
// methods at the markers; queueing, synchronization, and recycling are not copied.
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using VkCommandBuffer = uint64_t;
using VkFence = uint64_t;
using VkResult = int;
constexpr VkResult VK_SUCCESS = 0;
constexpr int VK_STRUCTURE_TYPE_SUBMIT_INFO = 4;
struct VkSubmitInfo {
  int sType = 0;
  uint32_t commandBufferCount = 0;
  const VkCommandBuffer* pCommandBuffers = nullptr;
};
#define REXGPU_ERROR(...) ((void)0)

namespace ui {
struct GpuBreadcrumbWork {};
namespace vulkan {
struct VulkanDevice {
  struct Queue {
    struct Acquisition { int queue() const { return 0; } };
  };
  std::vector<std::string> events;
  bool fail_next_submit = false;
  uint32_t queue_family_graphics_compute() const { return 0; }
  Queue::Acquisition AcquireQueue(uint32_t, uint32_t) { return {}; }
  VkResult SubmitAndUpdateLost(int, uint32_t count, const VkSubmitInfo*, VkFence fence) {
    events.push_back((count ? "submit:" : "fence:") + std::to_string(fence));
    if (count && std::exchange(fail_next_submit, false)) return -1;
    return VK_SUCCESS;
  }
};
}
}

class DeferredCommandBuffer {
 public:
  struct Streams { std::vector<uintmax_t> main, hoisted; };
  std::vector<uintmax_t> command_stream_, hoisted_stream_;
  std::vector<uintmax_t>* write_stream_ = &command_stream_;
  ui::GpuBreadcrumbWork breadcrumb_work_;
  void Reset();
  /* PRODUCTION_TAKE_STREAMS */
};
using CommandRecorder = DeferredCommandBuffer;

struct FakeTimeline {
  struct FenceAcquisition {
    uint64_t value;
    VkFence GetFenceForSubmitting() const { return value; }
  };
  uint64_t next = 1;
  std::optional<FenceAcquisition> AcquireFenceForSubmission(VkResult*) {
    return FenceAcquisition{next++};
  }
  VkResult AcquireFenceAndSubmit(uint32_t, uint32_t, uint32_t, const VkSubmitInfo*) {
    ++next;
    return VK_SUCCESS;
  }
};

class Submitter {
 public:
  struct CommandBuffer { uint64_t pool = 0; VkCommandBuffer buffer = 0; };
  struct Job {
    uint64_t submission = 0;
    CommandRecorder::Streams streams;
    std::vector<std::function<void(VkCommandBuffer)>> after_replay;
    CommandBuffer command_buffer;
    VkFence fence = 0;
    uint32_t gpu_time_slot = UINT32_MAX;
    std::function<void()> callback;
  };
  enum class RenderPassEnd { kSubmit };
  static constexpr uint32_t kNoGpuTimeSlot = UINT32_MAX;
  struct GpuTimeSubmission {
    uint64_t submission;
    uint32_t slot, start_kind;
    std::vector<uint32_t> marks;
  };
  struct Counters { uint64_t submissions = 0; } counters_;
  ui::vulkan::VulkanDevice device_;
  ui::vulkan::VulkanDevice* vulkan_device_ = &device_;
  std::unique_ptr<FakeTimeline> timeline_ = std::make_unique<FakeTimeline>();
  std::unique_ptr<CommandRecorder> recorder_ = std::make_unique<CommandRecorder>();
  bool open_ = false;
  uint64_t buffer_serial_ = 0;
  uint32_t open_gpu_time_slot_ = kNoGpuTimeSlot, open_gpu_start_kind_ = 0;
  std::vector<uint32_t> open_gpu_marks_;
  std::vector<GpuTimeSubmission> gpu_time_submitted_;
  std::vector<std::function<void()>> before_submit_;
  std::vector<std::function<void(VkCommandBuffer)>> after_replay_;
  std::vector<CommandBuffer> free_buffers_;
  std::deque<std::pair<uint64_t, CommandBuffer>> submitted_buffers_;
  std::unique_ptr<std::thread> submission_thread_;
  std::mutex submission_mutex_;
  std::condition_variable submission_request_cond_, submission_done_cond_;
  std::deque<Job> submission_jobs_;
  std::vector<Job> submission_free_jobs_;
  bool submission_shutdown_ = false;
  std::atomic<bool> submission_failed_{false};
  std::atomic<uint64_t> submission_submitted_{0}, callbacks_done_{0};
  uint64_t callbacks_queued_ = 0;
  bool fail_next_record_ = false;

  bool Submit();
  void SubmissionThread();
  void QueueAfterSubmissions(std::function<void()> fn);
  void AwaitQueued();
  uint64_t current() const { return timeline_->next; }
  void EndRenderPass(RenderPassEnd) {}
  void ReleaseOpenGpuTimeSlot() { open_gpu_time_slot_ = kNoGpuTimeSlot; }
  void DestroyCompleted() { submitted_buffers_.clear(); }
  bool AcquireCommandBuffer(CommandBuffer& out) { out.buffer = current(); return true; }
  bool RecordCommandBuffer(VkCommandBuffer buffer, const CommandRecorder::Streams* streams,
                           std::vector<std::function<void(VkCommandBuffer)>>& callbacks, uint32_t) {
    device_.events.push_back("record:" + std::to_string(buffer));
    if (std::exchange(fail_next_record_, false)) return false;
    if (streams && (streams->main.empty() || streams->hoisted.empty())) {
      throw std::runtime_error("Production Submit did not transfer both recorder streams");
    }
    for (auto& callback : callbacks) callback(buffer);
    return true;
  }
  void Start() { submission_thread_ = std::make_unique<std::thread>([this] { SubmissionThread(); }); }
  ~Submitter() {
    if (!submission_thread_) return;
    {
      std::lock_guard<std::mutex> lock(submission_mutex_);
      submission_shutdown_ = true;
    }
    submission_request_cond_.notify_one();
    submission_thread_->join();
  }
  void RecordFrame() {
    recorder_->command_stream_.assign(16 * 1024, current());
    recorder_->hoisted_stream_.assign(1024, current());
    open_ = true;
    if (!Submit()) throw std::runtime_error("Fake GPU submission unexpectedly failed");
  }
  size_t PoolSize() {
    std::lock_guard<std::mutex> lock(submission_mutex_);
    return submission_free_jobs_.size();
  }
  size_t RetainedBytes() {
    std::lock_guard<std::mutex> lock(submission_mutex_);
    size_t words = recorder_->command_stream_.capacity() + recorder_->hoisted_stream_.capacity();
    for (const auto& job : submission_free_jobs_) {
      words += job.streams.main.capacity() + job.streams.hoisted.capacity();
    }
    return words * sizeof(uintmax_t);
  }
};

/* PRODUCTION_METHODS */

void Require(bool value, const char* message) {
  if (!value) throw std::runtime_error(message);
}

void RepeatedFrames() {
  Submitter submitter;
  submitter.Start();
  size_t warmed_capacity = 0;
  for (unsigned frame = 0; frame < 6000; ++frame) {
    submitter.device_.events.clear();
    submitter.after_replay_.push_back([&](VkCommandBuffer buffer) {
      submitter.device_.events.push_back("replayed:" + std::to_string(buffer));
    });
    submitter.RecordFrame();
    auto owner = std::make_shared<int>(1);
    std::weak_ptr<int> weak = owner;
    submitter.QueueAfterSubmissions([&, owner] {
      submitter.device_.events.push_back("present");
    });
    owner.reset();
    submitter.AwaitQueued();
    const auto number = std::to_string(frame + 1);
    Require(submitter.device_.events == std::vector<std::string>{
        "record:" + number, "replayed:" + number, "submit:" + number, "present"},
        "Replay, GPU submission, and presentation order changed");
    Require(weak.expired(), "Completed callback retains captured resources");
    Require(submitter.PoolSize() == 1, "Callback-only jobs leaked into command-job pool");
    if (frame == 2) warmed_capacity = submitter.RetainedBytes();
    if (frame > 2) Require(submitter.RetainedBytes() == warmed_capacity,
                           "Command stream retained capacity grew after warmup");
  }
  Require(submitter.callbacks_done_ == 6000, "Repeated callback completion count wrong");
  std::cout << "PASS 6000 real threaded command/present cycles; pool and retained capacity bounded\n";
}

void CallbackBurst() {
  Submitter submitter;
  submitter.Start();
  std::vector<unsigned> order;
  for (unsigned i = 0; i < 10000; ++i) {
    submitter.QueueAfterSubmissions([&, i] { order.push_back(i); });
  }
  submitter.AwaitQueued();
  Require(order.size() == 10000, "Burst lost callbacks");
  for (unsigned i = 0; i < order.size(); ++i) Require(order[i] == i, "Callback ordering changed");
  Require(submitter.PoolSize() == 0, "Callback-only burst populated command-job pool");
  Require(submitter.callbacks_done_ == submitter.callbacks_queued_, "Burst completion count wrong");
  std::cout << "PASS 10000 callback-only jobs complete in order without pooling\n";
}

void FailureCompletion(bool fail_record) {
  Submitter submitter;
  submitter.fail_next_record_ = fail_record;
  submitter.device_.fail_next_submit = !fail_record;
  submitter.Start();
  submitter.RecordFrame();
  bool called = false;
  submitter.QueueAfterSubmissions([&] { called = true; });
  submitter.AwaitQueued();
  Require(submitter.submission_failed_, "GPU failure was not recorded");
  Require(!called, "Presentation callback ran after submission failure");
  Require(submitter.callbacks_done_ == 1, "Failed presentation did not complete waiter");
  Require(submitter.submission_submitted_ == 1, "Failed GPU work did not complete submission waiter");
  const auto expected = fail_record
      ? std::vector<std::string>{"record:1", "fence:1"}
      : std::vector<std::string>{"record:1", "submit:1", "fence:1"};
  Require(submitter.device_.events == expected, "Failed submission did not signal fallback fence");
  Require(submitter.PoolSize() == 1, "Failed callback polluted command-job pool");
  submitter.device_.events.clear();
  submitter.RecordFrame();
  submitter.QueueAfterSubmissions([&] { called = true; });
  submitter.AwaitQueued();
  Require(submitter.device_.events == std::vector<std::string>{"fence:2"},
          "Subsequent failed job should only signal its fence");
  Require(!called && submitter.callbacks_done_ == 2 && submitter.PoolSize() == 1,
          "Failure completion stopped making progress or leaked a callback job");
  std::cout << "PASS " << (fail_record ? "record" : "queue")
            << " failure completes callbacks/fences without presentation or pool growth\n";
}

int main() {
  try {
    {
      Submitter synchronous;
      bool called = false;
      synchronous.QueueAfterSubmissions([&] { called = true; });
      synchronous.AwaitQueued();
      Require(called && synchronous.callbacks_queued_ == 0 && synchronous.PoolSize() == 0,
              "Non-threaded callback behavior changed");
    }
    RepeatedFrames();
    CallbackBurst();
    FailureCompletion(true);
    FailureCompletion(false);
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
  }
}

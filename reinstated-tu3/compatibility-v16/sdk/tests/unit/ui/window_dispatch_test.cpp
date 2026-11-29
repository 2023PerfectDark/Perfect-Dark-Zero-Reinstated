#include <catch2/catch_test_macros.hpp>

#include <rex/cvar.h>
#include <rex/input/mnk/mnk_input_driver.h>
#include <rex/ui/window.h>
#include <rex/ui/windowed_app_context.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {
using rex::X_RESULT;
// Only the platform notification and native window operations are substituted.
// All queueing, dispatch, input polling, capture decisions and teardown execute
// the real WindowedAppContext, Window and MnkInputDriver implementations.
class TestContext final : public rex::ui::WindowedAppContext {
 public:
  using WindowedAppContext::DispatchPendingFunctionsFromUIThread;
  std::atomic<size_t> notifications{0};
  size_t quits = 0;
  bool WaitForNotifications(size_t count) {
    std::unique_lock lock(notification_mutex_);
    return notification_cv_.wait_for(lock, std::chrono::seconds(2), [&] {
      return notifications.load() >= count;
    });
  }

 protected:
  void NotifyUILoopOfPendingFunctions() override {
    {
      std::lock_guard lock(notification_mutex_);
      ++notifications;
    }
    notification_cv_.notify_all();
  }
  void PlatformQuitFromUIThread() override { ++quits; }

 private:
  std::mutex notification_mutex_;
  std::condition_variable notification_cv_;
};

class TestWindow final : public rex::ui::Window {
 public:
  explicit TestWindow(TestContext& context) : Window(context, "input test", 640, 480) {}
  ~TestWindow() override { EnterDestructor(); }
  std::vector<bool> relative_changes;
  bool SetRelativeMouseMode(bool enable) override {
    relative_changes.push_back(enable);
    return true;
  }

 protected:
  bool OpenImpl() override { return true; }
  void RequestCloseImpl() override {}
  std::unique_ptr<rex::ui::Surface> CreateSurfaceImpl(rex::ui::Surface::TypeFlags) override {
    return nullptr;
  }
  void RequestPaintImpl() override {}
};

class CaptureFixture {
 public:
  TestContext context;
  TestWindow window{context};
  rex::input::mnk::MnkInputDriver driver{nullptr, 0};
  rex::input::DeviceId id{};
  CaptureFixture() {
    for (const auto& [name, value] : std::vector<std::pair<const char*, const char*>>{
             {"mnk_mode", "true"}, {"mnk_passthrough", "false"}, {"mnk_mouse", "true"}}) {
      previous_.emplace_back(name, rex::cvar::GetFlagByName(name));
      REQUIRE(rex::cvar::SetFlagByName(name, value));
    }
    previous_look_ = rex::input::mnk::IsMouseLookActive();
    rex::input::mnk::SetMouseLookActive(true);
    REQUIRE(driver.Setup() == 0);
    std::vector<rex::input::DeviceInfo> devices;
    driver.EnumerateDevices(devices);
    REQUIRE(devices.size() == 1);
    id = devices.front().id;
  }
  ~CaptureFixture() {
    for (auto it = previous_.rbegin(); it != previous_.rend(); ++it)
      rex::cvar::SetFlagByName(it->first, it->second);
    rex::input::mnk::SetMouseLookActive(previous_look_);
  }
  void Attach() { driver.OnWindowAvailable(&window); }
  void Poll(size_t count = 1) {
    for (size_t i = 0; i < count; ++i) {
      rex::input::X_INPUT_STATE state{};
      REQUIRE(driver.GetDeviceState(id, &state) == X_ERROR_SUCCESS);
    }
  }
  void Look(bool active) { rex::input::mnk::SetMouseLookActive(active); }
  void Turn() { context.DispatchPendingFunctionsFromUIThread(); }

 private:
  std::vector<std::pair<std::string, std::string>> previous_;
  bool previous_look_ = false;
};
}  // namespace

TEST_CASE("UI dispatch yields between self-requeued callbacks", "[ui][dispatch]") {
  TestContext context;
  size_t calls = 0;
  std::function<void()> repeat;
  repeat = [&] {
    if (++calls < 200) CHECK(context.CallInUIThreadDeferred(repeat));
  };
  REQUIRE(context.CallInUIThreadDeferred(repeat));
  for (size_t turn = 1; turn <= 200; ++turn) {
    context.DispatchPendingFunctionsFromUIThread();
    CHECK(calls == turn);
  }
  CHECK(context.notifications == 200);
}

TEST_CASE("UI dispatch limits an existing backlog and preserves FIFO", "[ui][dispatch]") {
  TestContext context;
  std::vector<size_t> executed;
  for (size_t i = 0; i < 257; ++i)
    REQUIRE(context.CallInUIThreadDeferred([&, i] { executed.push_back(i); }));
  for (size_t expected : {64u, 128u, 192u, 256u, 257u}) {
    context.DispatchPendingFunctionsFromUIThread();
    CHECK(executed.size() == expected);
  }
  for (size_t i = 0; i < executed.size(); ++i) CHECK(executed[i] == i);
  context.DispatchPendingFunctionsFromUIThread();
  CHECK(executed.size() == 257);
}

TEST_CASE("UI dispatch defers work posted while executing its entry snapshot", "[ui][dispatch]") {
  TestContext context;
  std::vector<int> executed;
  for (int i = 0; i < 5; ++i) {
    REQUIRE(context.CallInUIThreadDeferred([&, i] {
      executed.push_back(i);
      CHECK(context.CallInUIThreadDeferred([&, i] { executed.push_back(i + 5); }));
    }));
  }
  context.DispatchPendingFunctionsFromUIThread();
  CHECK(executed == std::vector<int>{0, 1, 2, 3, 4});
  context.DispatchPendingFunctionsFromUIThread();
  CHECK(executed == std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
}

TEST_CASE("Explicit UI drains and quitting retain recursive full-drain behavior", "[ui][dispatch]") {
  TestContext context;
  size_t calls = 0;
  std::function<void()> repeat;
  repeat = [&] {
    if (++calls < 300) CHECK(context.CallInUIThreadDeferred(repeat));
  };
  REQUIRE(context.CallInUIThreadDeferred(repeat));
  SECTION("explicit lifetime fence") {
    context.ExecutePendingFunctionsFromUIThread();
    CHECK(calls == 300);
    CHECK(context.CallInUIThreadDeferred([] {}));
  }
  SECTION("quit lifetime fence") {
    context.QuitFromUIThread();
    CHECK(calls == 300);
    CHECK(context.HasQuitFromUIThread());
    CHECK(context.quits == 1);
    CHECK_FALSE(context.CallInUIThreadDeferred([] {}));
    context.QuitFromUIThread();
    CHECK(context.quits == 1);
  }
}

TEST_CASE("Context destruction drains callbacks posted during the final drain", "[ui][dispatch]") {
  size_t calls = 0;
  auto context = std::make_unique<TestContext>();
  rex::ui::WindowedAppContext* base = context.get();
  std::function<void()> repeat;
  repeat = [&] {
    if (++calls < 300) CHECK(base->CallInUIThreadDeferred(repeat));
  };
  REQUIRE(context->CallInUIThreadDeferred(repeat));
  context.reset();
  CHECK(calls == 300);
}

TEST_CASE("Synchronous UI calls keep inline and cross-thread completion guarantees", "[ui][dispatch]") {
  TestContext context;
  std::vector<int> order;
  REQUIRE(context.CallInUIThreadDeferred([&] { order.push_back(2); }));
  REQUIRE(context.CallInUIThreadSynchronous([&] { order.push_back(1); }));
  CHECK(order == std::vector<int>{1});
  context.ExecutePendingFunctionsFromUIThread();
  CHECK(order == std::vector<int>{1, 2});

  const auto ui_thread = std::this_thread::get_id();
  for (size_t i = 0; i < 130; ++i) REQUIRE(context.CallInUIThreadDeferred([] {}));
  std::atomic<bool> completed{false};
  bool accepted = false;
  std::thread::id execution_thread;
  std::thread worker([&] {
    accepted = context.CallInUIThreadSynchronous([&] { execution_thread = std::this_thread::get_id(); });
    completed = true;
  });
  CHECK(context.WaitForNotifications(132));
  context.DispatchPendingFunctionsFromUIThread();
  CHECK_FALSE(completed.load());
  context.DispatchPendingFunctionsFromUIThread();
  CHECK_FALSE(completed.load());
  // This full drain is also the cleanup guarantee if a preceding assertion fails.
  context.ExecutePendingFunctionsFromUIThread();
  worker.join();
  CHECK(accepted);
  CHECK(completed.load());
  CHECK(execution_thread == ui_thread);
}

TEST_CASE("Stable capture requests do not flood the UI loop", "[input][capture][dispatch]") {
  CaptureFixture f;
  f.Attach();
  f.Look(false);
  f.Poll(1000);
  CHECK(f.context.notifications == 0);
  f.Look(true);
  f.Poll(1000);
  CHECK(f.context.notifications == 1);
  f.Turn();
  REQUIRE(f.window.relative_changes == std::vector<bool>{true});
  CHECK(f.window.IsMouseCaptureRequested());
  for (size_t turn = 0; turn < 10; ++turn) { f.Poll(1000); f.Turn(); }
  CHECK(f.context.notifications == 1);
  CHECK(f.window.relative_changes.size() == 1);
  f.Look(false);
  f.Poll(1000);
  CHECK(f.context.notifications == 2);
  f.Turn();
  CHECK(f.window.relative_changes == std::vector<bool>{true, false});
  CHECK_FALSE(f.window.IsMouseCaptureRequested());
  f.Poll(1000);
  CHECK(f.context.notifications == 2);
}

TEST_CASE("Capture updates coalesce to the newest request before dispatch", "[input][capture]") {
  CaptureFixture f;
  f.Attach();
  f.Poll();
  f.Look(false); f.Poll();
  CHECK(f.context.notifications == 1);
  f.Turn();
  CHECK(f.window.relative_changes.empty());
  f.Look(true); f.Poll(); f.Turn();
  CHECK(f.context.notifications == 2);
  CHECK(f.window.relative_changes == std::vector<bool>{true});
}

TEST_CASE("Capture remains available after polling without a window or reattaching", "[input][capture]") {
  CaptureFixture f;
  f.Poll(1000);
  CHECK(f.context.notifications == 0);
  f.Attach(); f.Poll(); f.Turn();
  CHECK(f.window.relative_changes == std::vector<bool>{true});
  rex::ui::UIEvent closing(&f.window);
  f.driver.OnClosing(closing);
  CHECK(f.window.relative_changes == std::vector<bool>{true, false});
  f.Poll(1000);
  CHECK(f.context.notifications == 1);
  f.Attach(); f.Poll(); f.Turn();
  CHECK(f.context.notifications == 2);
  CHECK(f.window.relative_changes == std::vector<bool>{true, false, true});
}

TEST_CASE("Lost focus cancels queued capture and refocus permits a fresh request", "[input][capture]") {
  CaptureFixture f;
  f.Attach(); f.Poll();
  rex::ui::UISetupEvent event(&f.window);
  f.driver.OnLostFocus(event);
  f.Turn(); f.Poll(1000);
  CHECK(f.context.notifications == 1);
  CHECK(f.window.relative_changes.empty());
  f.driver.OnGotFocus(event);
  f.Poll(); f.Turn();
  CHECK(f.context.notifications == 2);
  CHECK(f.window.relative_changes == std::vector<bool>{true});
  f.driver.OnLostFocus(event);
  CHECK(f.window.relative_changes == std::vector<bool>{true, false});
}

TEST_CASE("Input detach drains capture callbacks behind a large UI backlog", "[input][capture][dispatch]") {
  CaptureFixture f;
  f.Attach();
  size_t background_calls = 0;
  for (size_t i = 0; i < 150; ++i)
    REQUIRE(f.context.CallInUIThreadDeferred([&] { ++background_calls; }));
  f.Poll();
  rex::ui::UIEvent closing(&f.window);
  f.driver.OnClosing(closing);
  CHECK(background_calls == 150);
  CHECK(f.window.relative_changes.empty());
  // The old capture callback must have been drained before driver destruction.
  f.context.ExecutePendingFunctionsFromUIThread();
  CHECK(background_calls == 150);
}

TEST_CASE("A rejected capture enqueue does not wedge later window attachment", "[input][capture]") {
  CaptureFixture f;
  f.Attach();
  f.context.QuitFromUIThread();
  f.Poll(10);
  CHECK(f.context.notifications == 0);
  rex::ui::UIEvent closing(&f.window);
  f.driver.OnClosing(closing);

  TestContext next_context;
  TestWindow next_window(next_context);
  f.driver.OnWindowAvailable(&next_window);
  f.Poll();
  next_context.ExecutePendingFunctionsFromUIThread();
  CHECK(next_context.notifications == 1);
  CHECK(next_window.relative_changes == std::vector<bool>{true});
  rex::ui::UIEvent next_closing(&next_window);
  f.driver.OnClosing(next_closing);
}

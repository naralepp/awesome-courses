#pragma once

#include <atomic>
#include <memory>

// Example dependency that may internally own threads/timers.
// The manager only controls ownership via shared_ptr.
class SessionRuntime final {
public:
    SessionRuntime() = default;
    ~SessionRuntime() = default;

    SessionRuntime(const SessionRuntime&) = delete;
    SessionRuntime& operator=(const SessionRuntime&) = delete;

    void doWork();
};

class GlobalManager final {
public:
    // Existing style for callers: unchanged singleton access pattern.
    static GlobalManager& instance() {
        static GlobalManager inst;
        return inst;
    }

    // Optional explicit lifecycle API for new calling code.
    // Existing callers do not need to call this.
    void initialize() {
        ensureRuntimeCreated();
    }

    // Idempotent, atomic-only shutdown. No locks, waits, or timers.
    void shutdown() {
        const bool alreadyShuttingDown = shutdownStarted_.exchange(true, std::memory_order_acq_rel);
        if (alreadyShuttingDown) {
            return;
        }

        std::atomic_store_explicit(&runtime_, std::shared_ptr<SessionRuntime>{}, std::memory_order_release);
    }

    // Optional helper for terminate() so shutdown is only called if initialized.
    bool wasInitialized() const {
        return initialized_.load(std::memory_order_acquire);
    }

    // Existing API path used by legacy code.
    // Lazy initialization keeps behavior backward compatible.
    std::shared_ptr<SessionRuntime> runtime() {
        auto current = std::atomic_load_explicit(&runtime_, std::memory_order_acquire);
        if (current) {
            return current;
        }
        return ensureRuntimeCreated();
    }

private:
    GlobalManager() = default;
    ~GlobalManager() = default;

    GlobalManager(const GlobalManager&) = delete;
    GlobalManager& operator=(const GlobalManager&) = delete;

    std::shared_ptr<SessionRuntime> ensureRuntimeCreated() {
        if (shutdownStarted_.load(std::memory_order_acquire)) {
            return std::shared_ptr<SessionRuntime>{};
        }

        auto current = std::atomic_load_explicit(&runtime_, std::memory_order_acquire);
        if (current) {
            initialized_.store(true, std::memory_order_release);
            return current;
        }

        auto candidate = std::make_shared<SessionRuntime>();
        std::shared_ptr<SessionRuntime> expected{};

        if (std::atomic_compare_exchange_strong_explicit(
                &runtime_,
                &expected,
                candidate,
                std::memory_order_acq_rel,
                std::memory_order_acquire)) {
            initialized_.store(true, std::memory_order_release);
            return candidate;
        }

        initialized_.store(true, std::memory_order_release);
        return expected;
    }

    std::shared_ptr<SessionRuntime> runtime_{};
    std::atomic<bool> initialized_{false};
    std::atomic<bool> shutdownStarted_{false};
};

inline void safeTerminate() {
    auto& mgr = GlobalManager::instance();
    if (mgr.wasInitialized()) {
        mgr.shutdown();
    }
}

#include "lock_only_singleton.hpp"

#include <iostream>

void SessionRuntime::doWork() {
    std::cout << "SessionRuntime::doWork()\n";
}

int main() {
    // Existing call path (legacy): no initialize() required.
    if (auto rt = GlobalManager::instance().runtime()) {
        rt->doWork();
    }

    // New call path (explicit lifecycle):
    GlobalManager::instance().initialize();

    // Program termination path:
    safeTerminate();
    return 0;
}

#include "FreeRTOSStub.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <unordered_map>

struct SimTaskInfo {
  std::thread thread;
  std::atomic<bool> cancelled{false};
  std::mutex notifyMutex;
  std::condition_variable notifyCv;
  uint32_t notifyCount = 0;
};

struct SimMutex {
  std::timed_mutex mutex;
  std::atomic<TaskHandle_t> owner{nullptr};
};

namespace {

struct TaskExit : std::exception {};

std::unordered_map<TaskHandle_t, SimTaskInfo*> s_tasks;
std::mutex s_tasksMutex;
std::recursive_mutex s_criticalMutex;

thread_local TaskHandle_t t_currentHandle = nullptr;
thread_local SimTaskInfo* t_currentInfo = nullptr;

inline void checkCancelled() {
  if (t_currentInfo && t_currentInfo->cancelled.load()) {
    throw TaskExit();
  }
}

}  // namespace

void vTaskDelay(unsigned ms) {
  checkCancelled();
  constexpr unsigned kSliceMs = 5;
  unsigned remaining = ms;
  while (remaining > 0) {
    const unsigned sleepMs = remaining < kSliceMs ? remaining : kSliceMs;
    std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
    remaining -= sleepMs;
    checkCancelled();
  }
}

BaseType_t xTaskCreate(void (*fn)(void*), const char*, unsigned, void* param, int, TaskHandle_t* handle) {
  auto* info = new SimTaskInfo();
  {
    std::lock_guard<std::mutex> lock(s_tasksMutex);
    s_tasks[info] = info;
  }
  info->thread = std::thread([fn, param, info]() {
    t_currentHandle = info;
    t_currentInfo = info;
    try {
      fn(param);
    } catch (const TaskExit&) {
    }
    t_currentHandle = nullptr;
    t_currentInfo = nullptr;
  });
  if (handle) {
    *handle = info;
  }
  return pdPASS;
}

void vTaskDelete(TaskHandle_t h) {
  if (h == nullptr) {
    if (t_currentInfo) {
      t_currentInfo->cancelled.store(true);
      throw TaskExit();
    }
    return;
  }

  SimTaskInfo* info = nullptr;
  {
    std::lock_guard<std::mutex> lock(s_tasksMutex);
    auto it = s_tasks.find(h);
    if (it != s_tasks.end()) {
      info = it->second;
      s_tasks.erase(it);
    }
  }

  if (!info) {
    return;
  }

  if (info == t_currentInfo) {
    info->cancelled.store(true);
    throw TaskExit();
  }

  info->cancelled.store(true);
  info->notifyCv.notify_all();
  if (info->thread.joinable()) {
    info->thread.join();
  }
  delete info;
}

TaskHandle_t xTaskGetCurrentTaskHandle() { return t_currentHandle; }

BaseType_t xTaskNotify(TaskHandle_t h, uint32_t value, eNotifyAction action) {
  if (!h) {
    return pdFALSE;
  }

  std::lock_guard<std::mutex> lock(h->notifyMutex);
  switch (action) {
    case eIncrement:
      h->notifyCount += (value == 0 ? 1U : value);
      break;
    case eSetValueWithOverwrite:
    case eSetValueWithoutOverwrite:
      h->notifyCount = value;
      break;
    case eSetBits:
      h->notifyCount |= value;
      break;
    case eNoAction:
    default:
      break;
  }
  h->notifyCv.notify_all();
  return pdTRUE;
}

uint32_t ulTaskNotifyTake(BaseType_t clearCountOnExit, TickType_t timeout) {
  if (!t_currentInfo) {
    return 0;
  }

  std::unique_lock<std::mutex> lock(t_currentInfo->notifyMutex);
  const auto ready = [&]() { return t_currentInfo->notifyCount > 0 || t_currentInfo->cancelled.load(); };
  if (timeout == portMAX_DELAY) {
    t_currentInfo->notifyCv.wait(lock, ready);
  } else {
    t_currentInfo->notifyCv.wait_for(lock, std::chrono::milliseconds(timeout), ready);
  }

  checkCancelled();

  if (t_currentInfo->notifyCount == 0) {
    return 0;
  }

  const uint32_t count = t_currentInfo->notifyCount;
  if (clearCountOnExit == pdTRUE) {
    t_currentInfo->notifyCount = 0;
    return count;
  }

  t_currentInfo->notifyCount--;
  return 1;
}

SemaphoreHandle_t xSemaphoreCreateMutex() { return new SimMutex(); }

BaseType_t xSemaphoreTake(SemaphoreHandle_t m, TickType_t timeout) {
  if (!m) {
    return pdFALSE;
  }

  if (!t_currentInfo) {
    m->mutex.lock();
    m->owner.store(nullptr);
    return pdTRUE;
  }

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);
  while (true) {
    if (m->mutex.try_lock()) {
      m->owner.store(t_currentHandle);
      return pdTRUE;
    }

    checkCancelled();

    if (timeout != portMAX_DELAY && std::chrono::steady_clock::now() >= deadline) {
      return pdFALSE;
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
}

BaseType_t xSemaphoreGive(SemaphoreHandle_t m) {
  if (!m) {
    return pdFALSE;
  }
  m->owner.store(nullptr);
  m->mutex.unlock();
  return pdTRUE;
}

TaskHandle_t xSemaphoreGetMutexHolder(SemaphoreHandle_t m) { return m ? m->owner.load() : nullptr; }

BaseType_t xQueuePeek(SemaphoreHandle_t m, void*, TickType_t) {
  if (!m) {
    return pdFALSE;
  }
  if (m->mutex.try_lock()) {
    m->mutex.unlock();
    return pdTRUE;
  }
  return pdFALSE;
}

void vSemaphoreDelete(SemaphoreHandle_t m) { delete m; }

void vSimTaskEnterCritical() { s_criticalMutex.lock(); }

void vSimTaskExitCritical() { s_criticalMutex.unlock(); }

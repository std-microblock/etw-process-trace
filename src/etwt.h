#pragma once

#include <Windows.h>
#include <atomic>
#include <condition_variable>
#include <evntcons.h>
#include <evntrace.h>
#include <future>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stdint.h>
#include <stdio.h>
#include <string>
#include <tdh.h>
#include <thread>
#include <variant>
#include <vector>


namespace etwt {

using PropertyValue =
    std::variant<std::wstring, std::string, int32_t, uint32_t, int64_t,
                 uint64_t, uint16_t, uint8_t, std::vector<uint8_t>>;

class Event {
public:
  explicit Event(PEVENT_RECORD pEvent);
  Event(const Event &other);
  Event &operator=(const Event &other);
  ~Event();

  class Iterator {
  public:
    using iterator_category = std::input_iterator_tag;
    using value_type = std::pair<std::wstring, PropertyValue>;
    using difference_type = ptrdiff_t;
    using pointer = const value_type *;
    using reference = const value_type &;

    Iterator(PEVENT_RECORD pEvent, PTRACE_EVENT_INFO pInfo, USHORT index);
    Iterator(const Iterator &other);
    Iterator &operator=(const Iterator &other);

    reference operator*() const;
    pointer operator->() const;
    Iterator &operator++();
    Iterator operator++(int);

    bool operator==(const Iterator &other) const;
    bool operator!=(const Iterator &other) const;

  private:
    PEVENT_RECORD pEvent_;
    PTRACE_EVENT_INFO pInfo_;
    USHORT index_;
    mutable std::pair<std::wstring, PropertyValue> current_value_;
    mutable bool value_cached_;

    void cache_value() const;
  };

  Iterator begin() const;
  Iterator end() const;

  template <typename T> std::optional<T> get(const std::wstring &name) const;

  uint32_t process_id() const { return pEvent_->EventHeader.ProcessId; }
  uint32_t thread_id() const { return pEvent_->EventHeader.ThreadId; }
  uint16_t event_id() const { return pEvent_->EventHeader.EventDescriptor.Id; }
  uint16_t version() const {
    return pEvent_->EventHeader.EventDescriptor.Version;
  }
  uint8_t level() const { return pEvent_->EventHeader.EventDescriptor.Level; }
  uint16_t task() const { return pEvent_->EventHeader.EventDescriptor.Task; }
  uint8_t opcode() const { return pEvent_->EventHeader.EventDescriptor.Opcode; }
  const GUID &provider_id() const { return pEvent_->EventHeader.ProviderId; }

  std::wstring provider_name() const;

private:
  PEVENT_RECORD pEvent_;
  std::unique_ptr<TRACE_EVENT_INFO[]> pInfo_;

  PropertyValue get_property_value(USHORT propertyIndex) const;
  std::wstring get_property_name(USHORT propertyIndex) const;
};

class KernelLoggerReader {
public:
  explicit KernelLoggerReader(ULONG enableFlags);
  ~KernelLoggerReader();

  class Iterator {
  public:
    using iterator_category = std::input_iterator_tag;
    using value_type = Event;
    using difference_type = ptrdiff_t;
    using pointer = const value_type *;
    using reference = const value_type &;

    Iterator(KernelLoggerReader *reader, bool end = false);

    reference operator*() const;
    pointer operator->() const;
    Iterator &operator++();
    Iterator operator++(int);

    bool operator==(const Iterator &other) const;
    bool operator!=(const Iterator &other) const;

  private:
    KernelLoggerReader *reader_;
    bool end_;
    Event current_event_;
    bool event_ready_;

    void fetch_next_event();
  };

  Iterator begin();
  Iterator end();

private:
  ULONG enableFlags_;
  TRACEHANDLE session_handle_;
  TRACEHANDLE trace_handle_;
  std::unique_ptr<EVENT_TRACE_PROPERTIES[]> trace_config_;
  DWORD buffer_size_;

  std::mutex event_mutex_;
  std::condition_variable event_cv_;
  std::atomic<bool> stop_requested_;
  std::unique_ptr<Event> current_event_;

  std::thread consumer_thread_;

  void initialize_session();
  void cleanup_session();

  void consumer_thread_func();

  static VOID WINAPI process_event_callback(PEVENT_RECORD pEvent);
  void process_event(PEVENT_RECORD pEvent);

  friend class Iterator;
};

} // namespace etwt
#include "etwt.h"
#include <basetsd.h>
#include <iostream>
#include <print>

namespace etwt {

Event::Event(PEVENT_RECORD pEvent) : pEvent_(pEvent), pInfo_(nullptr) {

  DWORD status = ERROR_SUCCESS;
  DWORD size = 0;

  status = TdhGetEventInformation(pEvent, 0, NULL, nullptr, &size);
  if (status == ERROR_INSUFFICIENT_BUFFER) {
    pInfo_ = std::make_unique<TRACE_EVENT_INFO[]>(size);
    if (pInfo_) {
      status = TdhGetEventInformation(pEvent, 0, NULL, pInfo_.get(), &size);
    }
  }
}

Event::Event(const Event &other) : pEvent_(other.pEvent_), pInfo_(nullptr) {

  if (other.pInfo_) {
    DWORD size = 0;

    DWORD status = TdhGetEventInformation(pEvent_, 0, NULL, NULL, &size);
    if (status == ERROR_INSUFFICIENT_BUFFER && size > 0) {
      pInfo_ = std::make_unique<TRACE_EVENT_INFO[]>(size);
      if (pInfo_) {

        status = TdhGetEventInformation(pEvent_, 0, NULL, pInfo_.get(), &size);
        if (status != ERROR_SUCCESS) {
          pInfo_.reset();
        }
      }
    }
  }
}

Event &Event::operator=(const Event &other) {
  if (this != &other) {

    pInfo_.reset();

    pEvent_ = other.pEvent_;

    if (other.pInfo_) {
      DWORD size = 0;

      DWORD status = TdhGetEventInformation(pEvent_, 0, NULL, NULL, &size);
      if (status == ERROR_INSUFFICIENT_BUFFER && size > 0) {
        pInfo_ = std::make_unique<TRACE_EVENT_INFO[]>(size);
        if (pInfo_) {

          status =
              TdhGetEventInformation(pEvent_, 0, NULL, pInfo_.get(), &size);
          if (status != ERROR_SUCCESS) {
            pInfo_.reset();
          }
        }
      }
    }
  }

  return *this;
}

Event::~Event() = default;

Event::Iterator::Iterator(PEVENT_RECORD pEvent, PTRACE_EVENT_INFO pInfo,
                          USHORT index)
    : pEvent_(pEvent), pInfo_(pInfo), index_(index), value_cached_(false) {}

Event::Iterator::Iterator(const Iterator &other)
    : pEvent_(other.pEvent_), pInfo_(other.pInfo_), index_(other.index_),
      value_cached_(false) {}

Event::Iterator &Event::Iterator::operator=(const Iterator &other) {
  if (this != &other) {
    pEvent_ = other.pEvent_;
    pInfo_ = other.pInfo_;
    index_ = other.index_;
    value_cached_ = false;
  }
  return *this;
}

void Event::Iterator::cache_value() const {
  if (!value_cached_) {
    if (pEvent_ && pInfo_ && index_ < pInfo_->TopLevelPropertyCount) {
      Event event(const_cast<PEVENT_RECORD>(pEvent_));
      std::wstring name = event.get_property_name(index_);
      PropertyValue value = event.get_property_value(index_);
      current_value_ = std::make_pair(name, value);
    } else {
    }
    value_cached_ = true;
  }
}

Event::Iterator::reference Event::Iterator::operator*() const {
  if (pInfo_ && index_ >= pInfo_->TopLevelPropertyCount) {
    static std::pair<std::wstring, PropertyValue> empty_value(
        L"", PropertyValue(std::wstring(L"")));
    return empty_value;
  }
  cache_value();
  return current_value_;
}

Event::Iterator::pointer Event::Iterator::operator->() const {
  if (pInfo_ && index_ >= pInfo_->TopLevelPropertyCount) {
    static std::pair<std::wstring, PropertyValue> empty_value(
        L"", PropertyValue(std::wstring(L"")));
    return &empty_value;
  }
  cache_value();
  return &current_value_;
}

Event::Iterator &Event::Iterator::operator++() {
  if (pInfo_ && index_ < pInfo_->TopLevelPropertyCount) {
    ++index_;
    value_cached_ = false;
  }
  return *this;
}

Event::Iterator Event::Iterator::operator++(int) {
  Iterator tmp(*this);
  ++(*this);
  return tmp;
}

bool Event::Iterator::operator==(const Iterator &other) const {

  USHORT this_property_count =
      (pInfo_ != nullptr) ? pInfo_->TopLevelPropertyCount : 0;
  USHORT other_property_count =
      (other.pInfo_ != nullptr) ? other.pInfo_->TopLevelPropertyCount : 0;

  bool this_at_end = (index_ >= this_property_count);
  bool other_at_end = (other.index_ >= other_property_count);

  if (this_at_end && other_at_end) {
    return true;
  }

  return pEvent_ == other.pEvent_ && pInfo_ == other.pInfo_ &&
         index_ == other.index_;
}

bool Event::Iterator::operator!=(const Iterator &other) const {
  return !(*this == other);
}

Event::Iterator Event::begin() const {
  return Iterator(pEvent_, pInfo_.get(), 0);
}

Event::Iterator Event::end() const {
  return Iterator(pEvent_, pInfo_.get(),
                  pInfo_ ? pInfo_.get()->TopLevelPropertyCount : 0);
}

template <>
std::optional<std::wstring>
Event::get<std::wstring>(const std::wstring &name) const {
  if (!pInfo_)
    return std::nullopt;

  for (USHORT i = 0; i < pInfo_.get()->TopLevelPropertyCount; i++) {
    std::wstring propName = get_property_name(i);
    if (propName == name) {
      PropertyValue value = get_property_value(i);
      if (std::holds_alternative<std::wstring>(value)) {
        return std::get<std::wstring>(value);
      }
    }
  }
  return std::nullopt;
}

template <>
std::optional<std::string>
Event::get<std::string>(const std::wstring &name) const {
  if (!pInfo_)
    return std::nullopt;

  for (USHORT i = 0; i < pInfo_.get()->TopLevelPropertyCount; i++) {
    std::wstring propName = get_property_name(i);
    if (propName == name) {
      PropertyValue value = get_property_value(i);
      if (std::holds_alternative<std::string>(value)) {
        return std::get<std::string>(value);
      }
    }
  }
  return std::nullopt;
}

template <>
std::optional<uint32_t> Event::get<uint32_t>(const std::wstring &name) const {
  if (!pInfo_)
    return std::nullopt;

  for (USHORT i = 0; i < pInfo_.get()->TopLevelPropertyCount; i++) {
    std::wstring propName = get_property_name(i);
    if (propName == name) {
      PropertyValue value = get_property_value(i);
      if (std::holds_alternative<uint32_t>(value)) {
        return std::get<uint32_t>(value);
      }
    }
  }
  return std::nullopt;
}

std::wstring Event::provider_name() const {
  if (!pInfo_ || pInfo_.get()->ProviderNameOffset == 0) {
    return L"";
  }
  return std::wstring(
      (LPWSTR)((PBYTE)(pInfo_.get()) + pInfo_.get()->ProviderNameOffset));
}

std::wstring Event::get_property_name(USHORT propertyIndex) const {
  if (!pInfo_ || propertyIndex >= pInfo_.get()->TopLevelPropertyCount) {
    return L"";
  }
  return std::wstring(
      (LPWSTR)((PBYTE)(pInfo_.get()) +
               pInfo_.get()->EventPropertyInfoArray[propertyIndex].NameOffset));
}

PropertyValue Event::get_property_value(USHORT propertyIndex) const {
  if (!pInfo_ || propertyIndex >= pInfo_.get()->TopLevelPropertyCount) {
    return std::wstring(L"");
  }
  std::unique_ptr<uint8_t[]> property_buffer_ = nullptr;
  DWORD property_buffer_size_ = 0;

  PROPERTY_DATA_DESCRIPTOR descriptor;
  DWORD propertySize = 0;
  DWORD status;

  ZeroMemory(&descriptor, sizeof(descriptor));
  descriptor.PropertyName =
      (ULONGLONG)((PBYTE)(pInfo_.get()) +
                  pInfo_.get()
                      ->EventPropertyInfoArray[propertyIndex]
                      .NameOffset);
  descriptor.ArrayIndex = 0;

  status = TdhGetPropertySize(pEvent_, 0, NULL, 1, &descriptor, &propertySize);
  if (status != ERROR_SUCCESS || propertySize == 0) {
    return std::wstring(L"");
  }

  if (propertySize > property_buffer_size_) {
    property_buffer_ = std::make_unique<uint8_t[]>(propertySize);
    property_buffer_size_ = propertySize;
  }

  status = TdhGetProperty(pEvent_, 0, NULL, 1, &descriptor,
                          property_buffer_size_, property_buffer_.get());
  if (status != ERROR_SUCCESS) {
    return std::wstring(L"");
  }

  USHORT inType =
      pInfo_.get()->EventPropertyInfoArray[propertyIndex].nonStructType.InType;
  switch (inType) {
  case TDH_INTYPE_UNICODESTRING:
    return std::wstring((LPWSTR)property_buffer_.get());
  case TDH_INTYPE_ANSISTRING:
    return std::string((LPSTR)property_buffer_.get());
  case TDH_INTYPE_INT32:
    return *(int32_t *)property_buffer_.get();
  case TDH_INTYPE_UINT32:
    return *(uint32_t *)property_buffer_.get();
  case TDH_INTYPE_INT64:
    return *(int64_t *)property_buffer_.get();
  case TDH_INTYPE_UINT64:
    return *(uint64_t *)property_buffer_.get();
  case TDH_INTYPE_UINT16:
    return *(uint16_t *)property_buffer_.get();
  case TDH_INTYPE_UINT8:
    return *(uint8_t *)property_buffer_.get();
  default: {

    std::vector<uint8_t> data(property_buffer_.get(),
                              property_buffer_.get() + propertySize);
    return data;
  }
  }
}

KernelLoggerReader::KernelLoggerReader(ULONG enableFlags)
    : enableFlags_(enableFlags), session_handle_(NULL),
      trace_handle_((ULONG_PTR)INVALID_HANDLE_VALUE), trace_config_(nullptr),
      buffer_size_(0), stop_requested_(false), current_event_(nullptr) {

  initialize_session();
}

KernelLoggerReader::~KernelLoggerReader() { cleanup_session(); }

void KernelLoggerReader::initialize_session() {
  buffer_size_ = sizeof(EVENT_TRACE_PROPERTIES) + sizeof(KERNEL_LOGGER_NAME);
  trace_config_ = std::make_unique<EVENT_TRACE_PROPERTIES[]>(buffer_size_);

  memset(trace_config_.get(), 0, buffer_size_);
  trace_config_.get()->Wnode.BufferSize = buffer_size_;
  trace_config_.get()->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
  trace_config_.get()->Wnode.ClientContext = 1;
  trace_config_.get()->Wnode.Guid = {
      0x9e814aad,
      0x3204,
      0x11d2,
      {0x9a, 0x82, 0x00, 0x60, 0x08, 0xa8, 0x69, 0x39}};
  trace_config_.get()->EnableFlags = enableFlags_;
  trace_config_.get()->LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
  trace_config_.get()->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);

  auto temp_config = std::make_unique<EVENT_TRACE_PROPERTIES[]>(buffer_size_);
  memcpy(temp_config.get(), trace_config_.get(), buffer_size_);

  uint32_t status =
      StartTrace(&session_handle_, KERNEL_LOGGER_NAME, temp_config.get());
  if (ERROR_SUCCESS != status) {
    if (ERROR_ALREADY_EXISTS == status) {
      std::cout << "The NT Kernel Logger session is already in use."
                << std::endl;
      status = ControlTrace(NULL, KERNEL_LOGGER_NAME, temp_config.get(),
                            EVENT_TRACE_CONTROL_STOP);
      if (SUCCEEDED(status)) {
        status = StartTrace(&session_handle_, KERNEL_LOGGER_NAME,
                            trace_config_.get());
        if (ERROR_SUCCESS != status) {
          std::cout << "Failed to start trace session: " << status << std::endl;
        }
      }
    } else {
      std::cout << "StartTrace() failed with " << status << std::endl;
    }
  }

  consumer_thread_ =
      std::thread(&KernelLoggerReader::consumer_thread_func, this);
}

void KernelLoggerReader::cleanup_session() {

  stop_requested_ = true;
  event_cv_.notify_all();

  if (consumer_thread_.joinable()) {
    consumer_thread_.join();
  }

  if (session_handle_) {
    ControlTrace(session_handle_, KERNEL_LOGGER_NAME, trace_config_.get(),
                 EVENT_TRACE_CONTROL_STOP);
  }
}

void KernelLoggerReader::consumer_thread_func() {
  EVENT_TRACE_LOGFILE trace;
  memset(&trace, 0, sizeof(trace));
  trace.LoggerName = const_cast<wchar_t *>(KERNEL_LOGGER_NAME);
  trace.LogFileName = NULL;
  trace.ProcessTraceMode =
      PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
  trace.Context = this;
  trace.EventRecordCallback = process_event_callback;
  trace.BufferCallback = +[](PEVENT_TRACE_LOGFILE logfile) -> ULONG {
    KernelLoggerReader *reader =
        static_cast<KernelLoggerReader *>(logfile->Context);
    if (logfile->EventsLost > 0)
      std::println("Events lost: {}", logfile->EventsLost);
    return TRUE;
  };

  trace_handle_ = OpenTrace(&trace);
  if (trace_handle_ == (TRACEHANDLE)INVALID_HANDLE_VALUE) {
    std::cout << "Failed to open trace handle" << std::endl;
    return;
  }

  ProcessTrace(&trace_handle_, 1, 0, 0);

  CloseTrace(trace_handle_);
}

VOID WINAPI KernelLoggerReader::process_event_callback(PEVENT_RECORD pEvent) {
  KernelLoggerReader *reader =
      static_cast<KernelLoggerReader *>(pEvent->UserContext);
  reader->process_event(pEvent);
}

void KernelLoggerReader::process_event(PEVENT_RECORD pEvent) {
  {
    std::lock_guard<std::mutex> lock(event_mutex_);

    current_event_ = std::make_unique<Event>(pEvent);
  }

  event_cv_.notify_one();
}

KernelLoggerReader::Iterator::Iterator(KernelLoggerReader *reader, bool end)
    : reader_(reader), end_(end), current_event_(nullptr), event_ready_(false) {
  if (!end) {
    fetch_next_event();
  }
}

KernelLoggerReader::Iterator::reference
KernelLoggerReader::Iterator::operator*() const {
  return current_event_;
}

KernelLoggerReader::Iterator::pointer
KernelLoggerReader::Iterator::operator->() const {
  return &current_event_;
}

KernelLoggerReader::Iterator &KernelLoggerReader::Iterator::operator++() {
  fetch_next_event();
  return *this;
}

KernelLoggerReader::Iterator KernelLoggerReader::Iterator::operator++(int) {
  Iterator tmp(*this);
  ++(*this);
  return tmp;
}

bool KernelLoggerReader::Iterator::operator==(const Iterator &other) const {
  return (end_ && other.end_) ||
         (reader_ == nullptr && other.reader_ == nullptr);
}

bool KernelLoggerReader::Iterator::operator!=(const Iterator &other) const {
  return !(*this == other);
}

void KernelLoggerReader::Iterator::fetch_next_event() {
  if (!reader_) {
    end_ = true;
    return;
  }

  std::unique_lock<std::mutex> lock(reader_->event_mutex_);
  reader_->event_cv_.wait(lock, [this] {
    return reader_->current_event_ != nullptr || reader_->stop_requested_;
  });

  if (reader_->stop_requested_) {

    end_ = true;
    return;
  }

  if (reader_->current_event_) {

    current_event_ = std::move(*reader_->current_event_);
    event_ready_ = true;
    reader_->current_event_.reset();
  }
}

KernelLoggerReader::Iterator KernelLoggerReader::begin() {
  return Iterator(this);
}

KernelLoggerReader::Iterator KernelLoggerReader::end() {
  return Iterator(nullptr, true);
}

} // namespace etwt
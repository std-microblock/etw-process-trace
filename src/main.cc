#include "krabs.hpp"
#include <Windows.h>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct ProcessNode {
  uint32_t pid;
  uint32_t parent_pid;
  std::wstring command_line;
  std::vector<std::shared_ptr<ProcessNode>> children;

  ProcessNode(uint32_t p, uint32_t pp, const std::wstring &cmd)
      : pid(p), parent_pid(pp), command_line(cmd) {}

  void print_tree_recursive(int indent = 0) const {

    for (int i = 0; i < indent; ++i) {
      std::wcout << L"  ";
    }
    std::wcout << L"PID: " << pid << L" - " << command_line << std::endl;

    for (const auto &child : children) {
      child->print_tree_recursive(indent + 1);
    }
  }

  std::shared_ptr<ProcessNode> find_recursive(uint32_t target_pid) {
    if (pid == target_pid) {

      for (auto &child : children) {
        if (child->pid == target_pid) {
          return child;
        }
      }
      return nullptr;
    }

    for (auto &child : children) {
      auto found = child->find_recursive(target_pid);
      if (found) {
        return found;
      }
    }

    return nullptr;
  }
};

class ProcessTree {
private:
  std::shared_ptr<ProcessNode> root_;
  bool allow_removal_;

  std::shared_ptr<ProcessNode>
  find_parent_recursive(std::shared_ptr<ProcessNode> node,
                        uint32_t parent_pid) {
    if (!node)
      return nullptr;

    if (node->pid == parent_pid) {
      return node;
    }

    for (auto &child : node->children) {
      auto found = find_parent_recursive(child, parent_pid);
      if (found) {
        return found;
      }
    }

    return nullptr;
  }

  std::shared_ptr<ProcessNode>
  find_node_recursive(std::shared_ptr<ProcessNode> node, uint32_t target_pid) {
    if (!node)
      return nullptr;

    if (node->pid == target_pid) {
      return node;
    }

    for (auto &child : node->children) {
      auto found = find_node_recursive(child, target_pid);
      if (found) {
        return found;
      }
    }

    return nullptr;
  }

  std::shared_ptr<ProcessNode>
  find_node_recursive(std::shared_ptr<ProcessNode> node,
                      uint32_t target_pid) const {
    if (!node)
      return nullptr;

    if (node->pid == target_pid) {
      return node;
    }

    for (const auto &child : node->children) {
      auto found = find_node_recursive(child, target_pid);
      if (found) {
        return found;
      }
    }

    return nullptr;
  }

  bool remove_node_recursive(std::shared_ptr<ProcessNode> &node, uint32_t pid) {
    if (!node)
      return false;

    for (auto it = node->children.begin(); it != node->children.end(); ++it) {
      if ((*it)->pid == pid) {
        node->children.erase(it);
        return true;
      }
      if (remove_node_recursive(*it, pid)) {
        return true;
      }
    }

    return false;
  }

public:
  ProcessTree(bool allow_removal = true)
      : root_(nullptr), allow_removal_(allow_removal) {}

  void add_process(uint32_t pid, uint32_t parent_pid,
                   const std::wstring &command_line) {
    auto node = std::make_shared<ProcessNode>(pid, parent_pid, command_line);

    if (!root_) {
      root_ = node;
      return;
    }

    auto parent = find_node_recursive(root_, parent_pid);
    if (parent) {
      parent->children.push_back(node);
    }
  }

  void remove_process(uint32_t pid) {
    if (!allow_removal_ || !root_)
      return;

    if (root_->pid == pid) {
      root_ = nullptr;
      return;
    }

    remove_node_recursive(root_, pid);
  }

  bool contains(uint32_t pid) const {
    return find_node_recursive(root_, pid) != nullptr;
  }

  std::shared_ptr<ProcessNode> get_root() const { return root_; }

  void print_tree(const std::wstring &title) const {
    if (root_) {
      std::wcout << L"\n=== " << title << L" ===" << std::endl;
      root_->print_tree_recursive();
      std::wcout << L"========================\n" << std::endl;
    }
  }
};

PROCESS_INFORMATION start_process(const std::wstring &command_line) {
  STARTUPINFOW si = {sizeof(si)};
  PROCESS_INFORMATION pi = {0};

  std::vector<wchar_t> cmd_line(command_line.begin(), command_line.end());
  cmd_line.push_back(L'\0');

  BOOL success = CreateProcessW(NULL, cmd_line.data(), NULL, NULL, FALSE, 0,
                                NULL, NULL, &si, &pi);

  if (!success) {
    throw std::runtime_error("Failed to create process");
  }

  return pi;
}

int main() {
  try {

    std::wcout << L"Starting process..." << std::endl;
    PROCESS_INFORMATION pi = start_process(L"cmd.exe");
    uint32_t target_pid = pi.dwProcessId;
    std::wcout << L"Started process with PID: " << target_pid << std::endl;

    ProcessTree process_tree(true);
    ProcessTree cmd_tree(false);

    process_tree.add_process(target_pid, 0, L"cmd.exe");
    cmd_tree.add_process(target_pid, 0, L"cmd.exe");

    std::wcout << L"Starting ETW Process Trace..." << std::endl;
    std::wcout << L"Monitoring process tree..." << std::endl;

    krabs::trace<krabs::details::kt> trace(L"Process Trace");
    krabs::kernel::process_provider provider;

    bool target_process_ended = false;

    provider.add_on_event_callback(
        [&](const EVENT_RECORD &record,
            const krabs::trace_context &trace_context) {
          krabs::schema schema(record, trace_context.schema_locator);
          krabs::parser parser(schema);

          uint32_t event_pid = schema.process_id();

          if (schema.event_opcode() == 1) {
            std::wstring cmdline;
            uint32_t parent_id = 0;
            uint32_t pid = 0;

            if (parser.try_parse(L"CommandLine", cmdline) &&
                parser.try_parse(L"ParentId", parent_id) &&
                parser.try_parse(L"ProcessId", pid)) {

              process_tree.add_process(pid, parent_id, cmdline);
              cmd_tree.add_process(pid, parent_id, cmdline);
            }
          } else if (schema.event_opcode() == 2) {
            uint32_t exit_code = 0;
            parser.try_parse(L"ExitStatus", exit_code);

            process_tree.remove_process(event_pid);

            if (event_pid == target_pid) {
              target_process_ended = true;
              std::wcout << L"Target process has ended!" << std::endl;
              trace.stop();
            }
          }
        });

    trace.enable(provider);
    trace.start();

    if (target_process_ended) {
      std::wcout << L"Final command line tree:" << std::endl;
    } else {
      std::wcout << L"Tracing ended before target process ended. Final command "
                    L"line tree:"
                 << std::endl;
    }
    cmd_tree.print_tree(L"Complete Command Line Tree");

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

  } catch (const std::exception &e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return 1;
  }

  return 0;
}
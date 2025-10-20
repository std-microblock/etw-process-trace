# Process Tree Monitor

A Windows ETW-based process monitoring tool that tracks and visualizes process creation and termination in real-time.

## Example Output

```
=== Complete Command Line Tree ===
PID: 1234 - cmd.exe
  PID: 5678 - notepad.exe example.txt
    PID: 9012 - powershell.exe -Command "Get-Process"
  PID: 3456 - calc.exe
========================
```

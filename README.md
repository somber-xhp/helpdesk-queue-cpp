# Help Desk Ticket System

A university IT desk serves waiting requests in first-in, first-out order.
Agents can inspect or cancel requests and undo their latest successful changes.

## Build and run

From the project directory, with a C++17 compiler and Python 3 for tests:

```sh
g++ -std=c++17 -O2 -Wall -Wextra -pedantic src/main.cpp -o helpdesk
./helpdesk
python3 tests/check.py ./helpdesk
./helpdesk --simulate data/sample_day.csv
```

## Design

- `Ticket` stores ID, student name, category, service minutes and a simulation arrival minute.
- `TicketQueue` is a circular array with a front index and a size. It doubles capacity when full. Enqueue is amortized O(1), dequeue is O(1), and positional insertion or deletion is O(n) in the worst case.
- `ActionStack` uses a vector with a custom LIFO interface. Each successful mutation logs its action, ticket and zero-based queue position. Undo removes the latest addition, restores a served ticket to the front and removes it from served history, or reinserts a cancellation at its original position. IDs increase during a session, including after undo.
- Print and search are O(n). Search reports a one-based position and adds service minutes for tickets ahead. Print sums the estimated service workload of the entire waiting queue.
- Load replaces the queue from a validated CSV, in file order, and starts a fresh undo and served history. Save writes only the waiting tickets. Loading in a fresh process starts new IDs above the largest ID in the loaded file.
- CSV columns are `id,student_name,category,minutes,arrival_minute`. Quoted commas and doubled quotes are supported. Names and categories must be single-line. CLI-created tickets use arrival minute 0 because interactive commands do not track a clock. The sample data is fictional.

## Commands and sample session

Commands accept quoted names, categories and file paths. Search names are exact and case-sensitive. Each matching ticket is printed. Use `print`, `cancel ID`, `serve`, `undo`, `load FILE`, `save FILE` and `quit`.

| Command typed | Output |
|---|---|
| `add "Alex Park" "Password reset" 8` | Added #1 |
| `add "Riley Chen" Wi-Fi 12` | Added #2 |
| `search name "Riley Chen"` | #2 position 2, estimated wait 8 min |
| `cancel 1` | Cancelled #1 |
| `undo` | Undid action on #1 |
| `serve` | Served #1 |
| `undo` | Undid action on #1 |
| `print` | Tickets #1 and #2 in order. Total waiting minutes: 20 |

## M4 simulation

The sample CSV contains ten requests. Sort by arrival time, keeping CSV order at ties. For each ticket in order, choose the agent with the earliest availability. Service starts at the later of arrival and availability. Wait is start minus arrival. Agents are identical and available from minute zero.

| Agents | Tickets | Average wait (min) | Longest wait (min) |
|---:|---:|---:|---:|
| 1 | 10 | 19.90 | 38 |
| 2 | 10 | 2.10 | 6 |

Simulation takes O(n log n + na) time for n tickets and a agents. The sample results are specific to these arrivals and service times.

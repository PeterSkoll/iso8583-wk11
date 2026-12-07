# W11D1 - Debugging Report

**Author:** Pedro Raul Patino Guerrero

## 1. Symptom and Reproduction

Locally rejected authorization requests returned correct ISO 8583
decline responses, but their SQLite records remained PENDING.

Reproduction command:

```bash
python3 week11/day01/test_acceptance.py build/gateway gateway/schema.sql --scenario local
```

Expected:

```text
('005001', 'DECLINED', '61')
('005002', 'DECLINED', '14')
('005003', 'DECLINED', '03')
```

Actual:

```text
('005001', 'PENDING', None)
('005002', 'PENDING', None)
('005003', 'PENDING', None)
```

## 2. GDB Investigation

The gateway was compiled in Debug mode and started under GDB.

```gdb
break session.cpp:303
run
backtrace 5
print request.mti
print response.mti
print reason
```

Observed values:

```text
request.mti = "0100"
response.mti = "0110"
reason = "61"
```

A temporary breakpoint was placed inside record_transaction:

```gdb
tbreak session.cpp:68
continue
print direction
print msg.mti
print is_request
print operation
backtrace 5
list
next
```

Observed values:

```text
direction = "request"
msg.mti = "0110"
is_request = true
operation = 0x0
```

The backtrace identified Session::start at line 303 as the caller.
The next command moved execution from line 68 to line 118,
confirming an early return.

## 3. Root Cause and Correction

The local decline path passed "request" as the direction argument
for a response message with MTI 0110.

This caused record_transaction to search for a request MTI.
No operation was found, so the function returned early without
updating the database.

File: gateway/src/session.cpp, line 303.

Before:

```cpp
record_transaction(response,"request");
```

After:

```cpp
record_transaction(response,"response");
```

The correction allows the response to be classified correctly
and the existing database record to be updated.

## 4. Final Test Results

```bash
cmake --build build -j2
ctest --test-dir build --output-on-failure
python3 week11/day01/test_acceptance.py build/gateway gateway/schema.sql --scenario normal
python3 week11/day01/test_acceptance.py build/gateway gateway/schema.sql --scenario local
```

Results:

| Test | Before | After |
|---|---|---|
| CTest | PASS (1/1) | PASS (1/1) |
| Normal acceptance | PASS | PASS |
| Local acceptance | FAIL | PASS |

All supplied tests passed after the correction.
The protocol, database schema and acceptance tests were unchanged.

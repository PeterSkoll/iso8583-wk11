# Week 11 - Day 2: Network Troubleshooting

**Student:** Pedro Raul Patino Guerrero  
**Date:** December 8, 2026

## 1. Incident description

The payment gateway failed to forward valid ISO 8583
requests successfully. Direct communication between the
client and the authorizer worked, but requests routed
through the gateway did not receive the expected response.

Both services remained operational after the failure.

## 2. Environment and preparation

The investigation was performed inside a Linux Docker
container using GCC 12.2.0, CMake, Python, SQLite,
strace and iproute2.

The gateway was compiled in Debug mode:

```sh
cmake -S gateway -B gateway/build -DCMAKE_BUILD_TYPE=Debug
cmake --build gateway/build -j2
ctest --test-dir gateway/build --output-on-failure
python gateway/tools/init_database.py --db gateway/lab.sqlite
```

Initial results:

- Gateway compilation: successful.
- Parser tests: 1/1 passed.
- Database initialization: successful.

## 3. Failure reproduction

The authorizer was started with:

```sh
python simulator/server.py --host 127.0.0.1 --port 8583 --spec simulator/specs/nibss-v1.16.json --rules simulator/rules/nibss-rules.json --framing binary-2 --timeout 300
```

The gateway was started with a temporary upstream timeout
of 30000 milliseconds for diagnostic purposes:

```sh
ISO8583_DB_PATH="$PWD/gateway/lab.sqlite" \
ISO8583_UPSTREAM_TIMEOUT_MS=30000 \
gateway/build/gateway 127.0.0.1:8584 127.0.0.1:8583
```

Direct baseline:

```sh
python simulator/client.py --host 127.0.0.1 --port 8583 --spec simulator/specs/nibss-v1.16.json --rules simulator/client-rules/network-sign-on.json --framing binary-2 --timeout 40
```

Gateway-mediated request:

```sh
python simulator/client.py --host 127.0.0.1 --port 8584 --spec simulator/specs/nibss-v1.16.json --rules simulator/client-rules/network-sign-on.json --framing binary-2 --timeout 40
```

### Direct communication

At 22:14:44.630, the client sent an MTI 0800 request.
At 22:14:44.841, it received an MTI 0810 response with
DE39 equal to 00.

Result: PASS. Response time approximately 211 ms.

### Gateway-mediated communication

At 22:14:55.285, the client sent an MTI 0800 request.
At 22:15:25.332, the connection closed without a complete
response.

Gateway output:

```text
[gateway] Upstream response timed out or disconnected
```

Client output:

```text
CLIENT CONNECTION ERROR: connection closed before the complete frame arrived
```

Result: FAIL. The incident was reproduced repeatedly.

## 4. Diagnostic evidence

### Process and socket inspection

Commands:

```sh
ps -eo pid,ppid,stat,etime,args
ss -ltnp
ss -tanp '( sport = :8583 or dport = :8583 or sport = :8584 or dport = :8584 )'
```

Both services were listening on their expected ports:

- Authorizer: 127.0.0.1:8583
- Gateway: 127.0.0.1:8584

During the failing request, the following established
connections were observed:

```text
State  Recv-Q Send-Q Local Address     Peer Address
ESTAB  0      0      127.0.0.1:47062   127.0.0.1:8584
ESTAB  0      0      127.0.0.1:8584    127.0.0.1:47062
ESTAB  0      0      127.0.0.1:58582   127.0.0.1:8583
ESTAB  0      0      127.0.0.1:8583    127.0.0.1:58582
```

Both TCP connections were established. The empty queues
indicated that no bytes were pending at the time of the
observation, but did not prove successful application
processing.

### System call tracing

Attaching strace to the existing gateway process failed
because of container ptrace restrictions:

```text
ptrace(PTRACE_SEIZE, 471): Operation not permitted
```

The restriction was handled by starting the gateway
directly under strace:

```sh
ISO8583_DB_PATH="$PWD/gateway/lab.sqlite" \
ISO8583_UPSTREAM_TIMEOUT_MS=30000 \
strace -f -yy -tt -T \
-e trace=network,poll,ppoll,select,pselect6,epoll_wait,read,write,close \
-o evidence/strace-before.log \
gateway/build/gateway 127.0.0.1:8584 127.0.0.1:8583
```

Relevant trace excerpts from the failing request:

```text
22:19:45.381172 recvfrom(7, "\0<", 2, ...) = 2
22:19:45.381674 recvfrom(7, [payload omitted], 60, ...) = 60
22:19:45.387347 sendto(13, "\0>...", 62, ...) = 62
22:19:45.387797 poll([{fd=13, events=POLLIN}], 1, 29999
```

The excerpts were shortened to avoid including complete
message payloads.

The gateway received a two-byte header containing
0x003C (60 decimal), followed by 60 payload bytes.

However, the outgoing frame contained a header of
0x003E (62 decimal), followed by only 60 payload bytes.

The gateway then waited for an upstream response.

## 5. Root cause

The defect was identified in gateway/src/session.cpp,
inside prepare_upstream_frame().

Original implementation:

```cpp
std::string prepare_upstream_frame(const std::string& message) {
    const std::string_view body(message.data()+2,message.size()-2);
    return encode_frame(body,message.size());
}
```

The binary-2 framing protocol requires the length header
to represent the payload length, excluding the header.

The function incorrectly used message.size(), which
included the two-byte header.

Consequently, the authorizer expected two additional
bytes that were never transmitted. It could not complete
the frame, while the gateway waited for a response.

This was an application-level framing defect, not a TCP
connection establishment failure.

Local rejections bypass the upstream framing function,
which explains why they were not affected.

## 6. Correction

The incorrect length calculation was replaced with the
actual payload length.

Corrected implementation:

```cpp
std::string prepare_upstream_frame(const std::string& message) {
    const std::string_view body(message.data()+2,message.size()-2);
    return encode_frame(body,body.size());
}
```

Only the incorrect length calculation was modified.
The client and authorizer were not modified.

## 7. Validation and regression testing

The gateway was rebuilt and the normal upstream timeout
of 3000 milliseconds was restored:

```sh
cmake --build gateway/build -j2
unset ISO8583_UPSTREAM_TIMEOUT_MS
ctest --test-dir gateway/build --output-on-failure
```

CTest results:

```text
1/1 Test #1: parser_complete ... Passed
100% tests passed, 0 tests failed out of 1
```

The original failing network sign-on scenario was
executed again through the corrected gateway.

At 22:23:12.870, the client sent an MTI 0800 request.
At 22:23:12.935, it received an MTI 0810 response
with DE39 equal to 00.

Response time: approximately 65 ms.

Gateway output:

```text
[gateway] forwarded MTI=0800 elapsed_ms=62
```

### Public tests

Command:

```sh
python tests/test_public.py gateway/build/gateway
```

Results:

```text
PASS direct authorizer exchange
[gateway] forwarded MTI=0800 elapsed_ms=2
PASS gateway-mediated exchange
```

### Local rejection regression

The gateway was started without the authorizer.
An invalid-Luhn authorization request was submitted
using the supplied client rules:

```sh
python simulator/client.py --host 127.0.0.1 --port 8584 --spec simulator/specs/nibss-v1.16.json --rules simulator/client-rules/authorization-invalid-luhn.json --framing binary-2 --timeout 40
```

Gateway output:

```text
[gateway] local decline MTI=0100 code=14 elapsed_ms=13
```

The gateway successfully completed the local rejection
path without requiring upstream communication.

## 8. Conclusion

The incident was caused by an incorrect binary-2 frame
length generated by the gateway.

Socket inspection, system call tracing and source code
analysis identified the mismatch between the advertised
length and the actual payload length.

Correcting the length calculation restored successful
gateway-mediated communication without increasing the
normal timeout or modifying the simulator.

The parser test, both public exchange tests and the
gateway local rejection check passed.

Only synthetic laboratory data was used during the
investigation.

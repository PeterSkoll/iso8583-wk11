# Week 11 — Day 2: Network troubleshooting

Read the worksheet before starting. Use Linux or WSL2. Install CMake, a C++17 compiler, Boost headers, SQLite development headers, Python 3, GDB, strace and iproute2. Use synthetic lab data only.

From this directory, prepare the environment:

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r simulator/requirements.txt
cmake -S gateway -B gateway/build -DCMAKE_BUILD_TYPE=Debug
cmake --build gateway/build -j2
ctest --test-dir gateway/build --output-on-failure
python gateway/tools/init_database.py --db gateway/lab.sqlite
```

Terminal 1 (authorizer, from `student/`, with the virtual environment active):

```sh
python simulator/server.py --host 127.0.0.1 --port 8583 --spec simulator/specs/nibss-v1.16.json --rules simulator/rules/nibss-rules.json --framing binary-2 --timeout 300
```

Terminal 2 (gateway, from `student/`):

```sh
ISO8583_DB_PATH="$PWD/gateway/lab.sqlite" ISO8583_UPSTREAM_TIMEOUT_MS=30000 gateway/build/gateway 127.0.0.1:8584 127.0.0.1:8583
```

Terminal 3 (client, with the virtual environment active):

```sh
python simulator/client.py --host 127.0.0.1 --port 8583 --spec simulator/specs/nibss-v1.16.json --rules simulator/client-rules/network-sign-on.json --framing binary-2 --timeout 40
python simulator/client.py --host 127.0.0.1 --port 8584 --spec simulator/specs/nibss-v1.16.json --rules simulator/client-rules/network-sign-on.json --framing binary-2 --timeout 40
```

The first command provides the direct baseline. Use the second to reproduce the incident. For final validation, restore the normal upstream timeout by omitting the override. Do not change the simulator to repair the gateway.

Public checks: `python tests/test_public.py gateway/build/gateway` runs the direct and gateway-mediated network management paths against the supplied simulator. The mediated check is expected to fail before repair. Parser tests are independent of the incident. Submit the corrected gateway archive and `REPORT.md` according to the worksheet.

1. TCP connections

A client successfully establishes a TCP connection to a remote server but never receives a response to its request. Does the successful connection prove that the remote application is functioning correctly? Explain your answer and identify three possible causes of this behavior.

No. A successful TCP handshake only confirms that the transport connection was established, not that the remote application processed the request. Possible causes are: (1) the application is blocked or overloaded and cannot process the request; (2) an incorrect or incomplete frame causes the receiver to wait for additional bytes; (3) a downstream service or database fails to respond, leaving the application waiting.

2. Socket inspection

Consider the simplified output from ss -tnp below. Explain what ESTAB, Recv-Q and Send-Q represent. What might explain the presence of 4096 bytes in the receive queue?

State  Recv-Q  Send-Q  Local Address    Peer Address
ESTAB  4096    0       127.0.0.1:5000   127.0.0.1:42130

ESTAB means that the TCP connection is established. Recv-Q represents the bytes received by the operating system but not yet read by the application. Send-Q represents the bytes sent but not yet acknowledged by the remote peer. The 4096 bytes in the receive queue indicate that the application has not consumed the incoming data. It may be blocked, overloaded or busy processing another operation. Additional observations are needed to determine the cause.

3. System call tracing

A process appears to be unresponsive. Running strace reveals that one of its threads remains blocked inside a poll() system call. What does this observation tell you about the thread's execution? Is it sufficient evidence to conclude that the application contains a defect? Justify your answer.

The thread is waiting inside poll() for a file descriptor to become ready, a timeout or an interruption. This alone is not evidence of a defect because an idle worker may legitimately wait for incoming data. I would identify the descriptor and its endpoints, check the requested events and timeout, and correlate the wait with the expected message, socket state and application logs.

4. Encrypted communication

Two payment systems communicate over TLS. A TCP connection is successfully established, but the TLS handshake fails. Explain why a successful TCP connection does not guarantee successful TLS communication. Identify three possible causes of a TLS handshake failure and describe how you would investigate them.

TCP establishes a byte stream; TLS separately negotiates a secure session and verifies identity. Three possible causes are: (1) an expired or untrusted certificate: inspect its validity, chain and verification error; (2) hostname mismatch: compare SNI and the requested hostname with the certificate SAN; (3) incompatible TLS versions or cipher suites: compare both endpoint configurations and handshake logs. I would use openssl s_client with hostname and certificate verification enabled.

5. Investigation methodology

A distributed application consists of three independent services. Users report intermittent transaction failures, but all three processes remain running. Describe a systematic investigation strategy to isolate the failing component. Explain how you would use application logs, timestamps, socket inspection and controlled experiments to support your conclusions.

I would first reproduce the failure and establish a successful baseline. Using a safe transaction identifier such as STAN or RRN, I would correlate logs and timestamps across all three services for the same attempt. I would use ps and ss to verify processes, endpoints, connection states and queues during the failure. Then I would test each boundary directly and compare it with the complete path, changing one variable at a time. If necessary, I would use strace or packet capture to narrow the cause, inspect the relevant code, apply the fix and repeat the original and regression tests.

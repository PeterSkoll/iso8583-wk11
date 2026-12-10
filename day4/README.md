# Week 11 Day 4 — Gateway lab

The supplied C++ gateway is the frozen Week 10 reference, without the new merchant permission enforcement. `schema.sql` has been extended with the new table and initial permission records. See the student worksheet for the requirements. All data in this lab is synthetic.

## Build

Linux with C++17, CMake, Boost headers, SQLite development headers, and Python 3. On Ubuntu:

```sh
sudo apt-get install cmake g++ libboost-dev libsqlite3-dev python3 sqlite3
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j2
ctest --test-dir build --output-on-failure
python3 tools/init_database.py --db payments.sqlite
```

## Manual integration environment

Open three terminals in this project directory. In terminal 1, start the local synthetic authorizer:

```sh
python3 tools/lab_peer.py authorizer --port 8501
```

In terminal 2, start the gateway:

```sh
ISO8583_DB_PATH="$PWD/payments.sqlite" ./build/gateway 127.0.0.1:8500 127.0.0.1:8501
```

In terminal 3, send synthetic traffic with the client. The following is simply an example of the command interface, not an acceptance test:

```sh
python3 tools/lab_peer.py client --mti 0200 --de3 000000 --merchant MERCHANT0000001
```

Use `python3 tools/lab_peer.py client --help` to view its options. The peer supports the small set of fields needed for manual exercises; it is not a full NIBSS simulator. It records traffic reaching the authorizer and prints response codes at the client. Use unique correlation values for independent requests. Inspect the SQLite file and gateway logs to collect evidence. Change permissions only in the disposable lab database, not through the gateway.

The inherited `tests/test_gateway_integration.py` and `tests/public/test_persistence.py` are historical exercises from earlier gateway revisions, not the acceptance suite for this assignment. Their older assumptions may not match the current gateway or new permission rules. Use the CTest parser tests and your own integration evidence; the instructor evaluates the new policy with undisclosed tests.

Do not submit build output or the lab database. Submit source and build configuration in your Git repository, and complete the worksheet with the requested answers, evidence and clone URL.

1. Business-driven software evolution

Software must adapt to the needs of the business. Even if the communication protocol remains unchanged, a new commercial strategy may introduce new restrictions or services. For example, the gateway must enforce different merchant permissions while continuing to use the same ISO 8583 message structure.

2. Business policy and protocol

Yes. A transaction can have a valid message structure and still violate a business rule. For example, a merchant may send a correctly formatted refund request but lack permission to perform refunds. In this case, the gateway rejects the transaction locally with response code 58.

3. Data-driven business rules

Storing policies in a database allows the business to update permissions without modifying, recompiling or redeploying the application. It also makes the rules easier to maintain and keeps the business policy separate from the application logic.

4. Database evolution

Existing transaction records must be preserved because they are needed for reconciliation, audits, disputes and investigations. Two risks are losing or corrupting historical data and introducing incompatible database structures that cause existing queries or application functions to fail.

5. Regression testing

Tests designed for a new requirement only verify the new functionality. Regression testing is necessary to confirm that existing features, validations, transaction flows and database persistence continue to work correctly before deployment.

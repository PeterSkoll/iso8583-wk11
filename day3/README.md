# W11D3 — Payment gateway starter project

This is the existing gateway baseline for the capstone. See the student worksheet for the new requirement. All acceptance tests are instructor-only. The RB-01 unit tests are included in this project.

## Build (Linux / WSL)

Requires C++17, CMake, Boost headers, SQLite development headers and Python 3.

```sh
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build -j2
python3 tools/init_database.py --db gateway.sqlite
ISO8583_DB_PATH="$PWD/gateway.sqlite" ./build/gateway 127.0.0.1:8500 127.0.0.1:8501
```

Start the existing classroom authorizer on the configured upstream address before sending traffic. The gateway uses the existing two-byte length-prefixed ISO 8583 interface. For the baseline build, testing is disabled because the original test file is not included. The feature branch adds the RB-01 test target.

Submit the completed worksheet with the repository clone URL. Keep the implementation and runnable unit tests in your repository. Do not change the database schema for Day 3.

## Part A: Conceptual questions

**1. Why can an operational payment gateway become unsuitable for the business even if its software contains no defects?**

A gateway can work correctly according to its original rules, but the business requirements can change. For example, if a bank starts requiring expiration validation, the gateway must reject expired cards before forwarding them. The old behavior is no longer enough, even if there are no bugs.

**2. Explain the difference between a defect correction and a change required by a new business specification. Give one example of each.**

A defect correction fixes behavior that does not follow an existing requirement. For example, fixing an amount limit that incorrectly accepts the maximum amount. A specification change adds or modifies a requirement, such as adding card expiration validation that was not required before.

**3. Why can a mandatory bank deadline affect the way a business prioritizes software maintenance?**

A bank deadline can be mandatory, so the company has to finish and test the change before it takes effect. Other maintenance tasks may need to wait to avoid missing the deadline and failing to meet the bank requirement.

**4. Why is it important to preserve the behavior of transactions that are outside the scope of a new requirement?**

Transactions outside the new requirement already support normal business operations. If their behavior changes by mistake, valid payments could be rejected or merchants could have problems. Keeping the scope small reduces the risk of breaking existing functionality.

**5. Explain why implementing a new business rule is not, by itself, sufficient evidence that a software change is ready for delivery.**

Writing the new rule is not enough because the code may still have errors or affect existing behavior. Automated tests should check valid and invalid cases, boundaries and exempt messages. The results and Git history also help another developer rebuild and verify the change.

## Part B: RB-01

### Design and scope

I added expiration_decision in rb01.cpp and call it in Session::start after parsing and before forwarding. It checks request MTIs (third digit 0) with DE14, except reversal class 4. It does not check DE3. The session passes the UTC receipt year; tests pass fixed years. The rule checks real MMDD dates, leap years and YYMM expiration dates (2000–2099). It returns 30 for invalid dates and 54 for expired cards. A card is valid through its expiration month. The existing local response path uses the matching response MTI and correlation fields. Reversals, advice, responses, requests without DE14, undecodable messages and existing gateway rules keep their original behavior. I did not change the parser definitions, database schema, authorizer or transport.

### Baseline build

```sh
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build -j2
```

Local verification result: `[100%] Built target gateway`.

### Unit tests

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build -j2
ctest --test-dir build --output-on-failure
./build/test_rb01
```

Local verification output (key lines):

```text
1/1 Test #1: rb01 ... Passed
100% tests passed, 0 tests failed out of 1
24/24 RB-01 cases passed
```

The test cases use fixed years and synthetic card data. An empty decision means continue existing processing, not approval.

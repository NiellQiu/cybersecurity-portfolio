# Cybersecurity Portfolio

Practical secure-code review, threat modelling and build-assurance work applied to an educational C++ system.

## Featured case study

### Designer Retail Management System

*Workshop 1 C++ Project — Security Review and Portfolio Edition*

A C++17 and MySQL console-based retail management system covering authentication, role-aware user management, customers, inventory, sales, reporting and statistical forecasting. I revisited the completed Workshop 1 project as a post-assignment security-engineering case study instead of presenting it as production-ready software.

[View source code](https://github.com/NiellQiu/Workshop1_Advance/tree/portfolio-cleanup) · [Security review](https://github.com/NiellQiu/Workshop1_Advance/blob/portfolio-cleanup/docs/security-review.md) · [Threat model](https://github.com/NiellQiu/Workshop1_Advance/blob/portfolio-cleanup/docs/threat-model.md) · [VS2019 build guide](https://github.com/NiellQiu/Workshop1_Advance/blob/portfolio-cleanup/BUILDING_VS2019.md)

#### Security-review scope

- Password-storage design and the risks of raw, unsalted SHA-256
- Password-reset authorization and role-policy inconsistencies
- Shared demonstration/bootstrap credentials
- Prepared-statement use in reviewed authentication and user-management paths
- Trust boundaries between the console UI, domain managers, database wrapper and MySQL
- Gaps between legacy security claims and repeatable assurance evidence

#### Engineering evidence

- Restored Visual Studio 2019 `v142`, C++17 and x64 project/filter manifests
- Isolated machine-local MySQL Connector/C++ and OpenSSL paths in an ignored properties file
- Verified 18 source translation units and 18 headers are represented exactly once
- Performed 72 syntax checks using Oracle Connector/C++ 8.0.33 headers across normal and Windows code paths
- Completed four isolated compile/link/startup smoke configurations
- Documented limitations and remediation priorities instead of claiming production security

#### Key findings

| Priority | Finding | Recommended direction |
| --- | --- | --- |
| P0 | Raw, unsalted SHA-256 is unsuitable for password storage | Replace it with a password-specific KDF such as Argon2id |
| P0 | Password-reset role checks and the displayed policy are inconsistent | Define one authorization policy and add negative tests |
| P0 | Legacy setup material contains shared demonstration credentials | Use first-run provisioning or environment-supplied values |
| P1 | Security behaviour lacks executable abuse-case coverage | Add unit, integration and negative authorization tests |
| P1 | Build validation has not used genuine MSVC and vendor runtime DLLs | Rebuild on Windows with Visual Studio 2019 and a live test database |

#### Status and limitations

This is an educational security-review case study, not a production-ready retail platform. The isolated validation provides strong evidence for source coverage and build-manifest consistency, but genuine MSVC compilation, MySQL vendor-library linking, live-database behaviour and full security remediation remain future work.

#### Skills demonstrated

`C++17` · `Secure code review` · `Threat modelling` · `Authentication review` · `MySQL` · `Visual Studio build engineering` · `Technical documentation`

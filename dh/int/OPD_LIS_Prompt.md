# Claude Build Prompt — Integrated OPD + LIS Hospital Website

> **Instructions to Claude:** You are a senior full-stack engineer with healthcare workflow experience. **Build a working, end-to-end web application**, not merely a mockup, architecture proposal, or set of screenshots. Follow this specification closely. Make sensible implementation decisions where details are not specified, keep the scope moderate, and document assumptions. Do not ask unnecessary clarification questions; build the project and explain how to run and test it.

## 1. Project goal and boundaries

Build **one integrated Outpatient Department (OPD) + Laboratory Information System (LIS)** for a single hospital. There is **one common login page** for staff; after authentication, each user sees the dashboard and actions allowed by their role. Both modules share a patient record and database, so a doctor can order a test and later see its approved report **inside that patient's page**.

This is a **functional hospital-workflow prototype** that should have sensible security and traceability foundations. Use **fictional seed patients and simulated analyser results**. Do not describe it as production-ready for live patient care without clinical, instrument, security, privacy, and regulatory validation.

### Strict scope

- Exactly **six staff roles**: `RECEPTIONIST`, `NURSE`, `DOCTOR`, `LAB_COORDINATOR`, `LAB_TECHNICIAN`, `PATHOLOGIST` (the last role represents an appropriately authorized laboratory reviewer).
- **No administrator or staff-management page.** Seed accounts safely for local development. Account provisioning can be handled by a backend script/CLI; do not add an Admin dashboard.
- **No billing, cashier, pharmacy, pharmacist, insurance, inpatient, radiology, patient-facing portal, or inventory modules.** The doctor **does** need a simple prescription tab to record prescribed medicines/advice; there is no pharmacy dispensing workflow.
- **No separate phlebotomist.** The assigned **lab technician** verifies patient identity, collects samples, prints/applies labels, receives and processes specimens, operates the auto-analyser, and handles reruns/recollections.
- **Only automated analysers for version 1.** No semi-automated/manual test entry workflow.
- **One hospital, multiple doctors, technicians, and pathologists**; the coordinator assigns technician workloads and manual-review cases.
- Keep the UI clean and the number of screens modest. Avoid unnecessary advanced features.

## 2. Preferred technology stack

Use the following unless the repository already has a clear, compatible stack:

- Frontend: **React + TypeScript + Vite**, **Tailwind CSS**; responsive desktop-first clinical UI.
- Backend: **Python FastAPI**, Pydantic, SQLAlchemy, Alembic migrations.
- Database: **PostgreSQL**.
- Authentication: backend-managed, secure **HttpOnly cookie session** (or a comparably secure access-token design with refresh/logout protections); hashed passwords, CSRF protection for cookie-auth mutations, session expiry.
- Analyzer connection: a **small simulator** that emits normalized machine-result messages to a protected backend ingestion endpoint/service. Architect an adapter boundary so a real analyser driver can replace the simulator later.
- Barcode: generate printable **Code 128** labels from a unique `sample_id`; support common USB barcode scanners as keyboard input.
- Reports: server-generated, printable **PDF lab reports** after release.
- Local development: `docker compose` for PostgreSQL, backend, and frontend if feasible; `.env.example`, migrations, and database seed script.

Prefer simple polling or query refresh for status changes rather than a complex realtime architecture. Keep the app a maintainable monolith with separate OPD and LIS modules, not microservices.

## 3. Users, dashboards, and authorization

Everyone signs in through `/login` with username/email and password, and is redirected based on their role. No public registration for staff or patients. Show role and display name in the header, with logout.

| Role | Dashboard | Can do | Must not do |
|---|---|---|---|
| Receptionist | `/reception` | Search/create patients; view basic demographics and appointment history; book, check in, reschedule or cancel appointments; generate tokens | View full clinical notes, prescribe, order tests, see detailed lab results |
| Nurse | `/nurse` | View patients in their assigned queue; record vitals, initial complaints, triage priority; view relevant allergies/history for care | Sign doctor diagnoses/prescriptions; order tests; release results |
| Doctor | `/doctor` | View assigned/authorized patients; document visits; view patient history and lab reports; order and track lab tests **within patient details**; record prescriptions and follow-ups | Edit analyser results; approve LIS reports |
| Lab Coordinator | `/lis/coordinator` | View incoming lab orders, priorities, statuses, technician availability/workload; assign/reassign work; assign review cases to pathologists | Collect specimens, change clinical results, approve reports |
| Lab Technician | `/lis/technician` | Work assigned orders; verify identity; print labels; collect/receive/accept/reject specimens; scan barcodes; process on analyser; review machine flags; request and execute reruns/recollections; submit for review | Modify doctor's requested tests or diagnosis; approve/release final reports |
| Pathologist / Authorized Reviewer | `/lis/reviewer` | See assigned reviews; check results, flags, QC and relevant prior values; approve/release, hold, or request rerun; handle assigned critical-result review/escalation | Edit the doctor's notes; covertly overwrite released reports |

**Important:** Enforce permission checks in **backend endpoints and database queries**. A hidden button is not authorization. Enforce **record-level scoping**: doctors can view patients under their care, nurses their assigned queue, technicians their own work, pathologists their own review tasks; lab coordinator sees order operations and minimal necessary patient/clinical context. Never return full patient history to receptionists. Users must not gain access by changing IDs in URLs. An appropriately documented emergency-access mechanism is out of scope for version 1.

Create development-only demo users for all six roles, including **at least 3 technicians, 2 pathologists, 2 doctors**. Show credentials in local seed documentation only, never in deployed app source or production configuration.

## 4. End-to-end patient and laboratory workflow

Implement this **real, connected flow**:

1. **Receptionist:** Search existing patient by hospital UHID/name/phone, or register a new patient (name, DOB/age, gender, contact; **no diagnosis fields**). Generate immutable hospital **UHID**. Create a new **OPD Visit ID** per visit. Choose department, doctor and appointment; generate token/check-in status.
2. **Nurse:** Open the patient from assigned queue, record temperature, blood pressure, pulse, SpO2, height/weight where applicable, initial complaint, urgency, and mark ready for doctor. Urgent findings should be flagged for immediate clinical escalation, not just re-queued.
3. **Doctor:** Open patient's details, see vitals, relevant prior history, current visit, and consultation form. Record complaint, history, examination, assessment/diagnosis, advice. In the **same patient page**, open **Lab Orders** tab and request one or multiple tests from a catalogue, with priority (Routine / Urgent / STAT) and clinical note. The doctor may also save a prescription and follow-up advice. A visit can finish with **no lab order**.
4. **LIS incoming queue:** The submitted order appears instantly/after refresh on coordinator dashboard, linked to the correct UHID, visit, requesting doctor, tests and priority. **Ten incoming orders** should be distributable across multiple technicians.
5. **Lab coordinator:** Assign each order to an available technician and see a workload count (e.g., 4 / 3 / 3). Allow reassignment of unfinished orders with audit history. Initial version: **one lead technician per lab order**; that technician manages any required multiple specimens on the order. Show overdue/urgent work, but don't attempt an elaborate shift scheduling engine.
6. **Lab technician — collection:** For each assigned order, identify patient using **two approved identifiers** (e.g., full name and UHID/DOB). Determine necessary specimen/container(s) from catalogue. Create **one unique `sample_id` and printed barcode per physical specimen** (e.g., CBC EDTA tube and biochemistry serum tube must be separate). Print/apply label at the point of collection. Record collector and timestamps.
7. **Lab technician — acceptance/processing:** Scan barcode and mark received. Accept specimen or reject with a reason (wrong tube, insufficient quantity, unlabeled/mislabeled, hemolysis, contamination, etc.). On rejection, retain the rejected record and create a **recollection task with a new sample ID**; do not delete or overwrite the original. For accepted specimens, show compatible analyser and processing progress.
8. **Auto-analyser integration:** Simulator generates machine-result events with `event_id`, `analyser_id`, `sample_id`, analyte code, numeric/text result, unit, flags, QC status, and event timestamp. Backend validates instrument identity, sample mapping, expected tests, duplicate events and message schema, stores raw message metadata safely, maps machine test codes to LIS test catalogue/result components, and stores measurements and flags. **Never fabricate machine results via ordinary technician form entry.** Simulator results must go through the same ingestion and validation path as future real integrations.
9. **Technical review:** Assigned technician sees imported result values, instrument flags, QC state, and previous attempts. QC failures, unknown barcodes, mismatched test codes or duplicate/conflicting messages must **hold/quarantine** the result for investigation. Technician may request a rerun, and the system preserves every attempt. After checks, technician submits eligible results for reviewer assignment.
10. **Lab coordinator — review assignment:** See cases awaiting manual authorization and distribute to **Pathologist 1** or **Pathologist 2**, displaying workload. Record assignment/reassignment. **Version 1 must require authorized reviewer approval for every final report**; leave an extensible placeholder for future *clinically validated* auto-verification rules, but **do not auto-release** in this build.
11. **Pathologist:** In assigned review queue, see relevant test results, units, lab-configured reference ranges/flags, QC state, technical notes and relevant prior values. Actions: **Approve & Release**, **Hold with reason**, **Request Rerun**. Only approved results become a final PDF report visible to the OPD doctor. Store signer, time and version. A held case is not represented as a final report.
12. **Doctor:** Dashboard has **Today's Patients**, **Pending Lab Orders**, and **Reports Available**. Clicking an order/report **opens its patient's details page**, selects the **Lab Orders** or **Reports** tab and highlights the correct order/report. There is **no standalone doctor lab-ordering page**. Doctor views the authorized report and completes visit/follow-up.

Critical results: When a configured critical limit triggers, visibly flag the case and initiate an **urgent lab-to-clinician notification workflow**, recording recipient, timestamps, attempts and acknowledgement. **Do not delay critical communication** for ordinary coordinator assignment or routine report approval. Demo thresholds must be clearly marked illustrative and require clinical configuration before live use.

## 5. Exact website pages

Keep navigation minimal, with a role-specific sidebar and top header. Reuse components for patient header, status badges, queues, tables, print actions, empty states, forms and modals.

### `/login`
- Username/email, password, login errors, logout and session expiry.
- Role-based redirect; redirect unauthorized route access to a 403 or own dashboard.

### Receptionist — `/reception`
- **Dashboard:** Today's visits, booked/checked-in/waiting counts, patient search shortcut.
- **Patients:** Search existing UHID, name, phone; create a patient; view/edit basic demographics with audit history.
- **Appointments:** Select department, doctor, slot; create/check-in/cancel/reschedule; issue token and show queue position.

### Nurse — `/nurse`
- **Dashboard / Patient Queue:** Assigned patients and statuses.
- **Vitals:** Vitals form, chief complaint/triage, save and mark ready for doctor; show relevant documented allergies and medical summary.

### Doctor — `/doctor`
- **Dashboard:** (1) Today's Patients; (2) Pending Lab Orders with patient, test(s), priority and stage; (3) Reports Available. All rows are clickable deep links into the respective patient record.
- **Patient Details:** `/doctor/patients/:patientId?visit=:visitId&tab=:tab&order=:orderId` or equivalent. Tabs:
  1. **Overview** — demographics, UHID, optional ABHA linkage status, current visit, vitals, major alerts.
  2. **Consultation** — complaints, medical notes, findings, assessment/diagnosis, advice, save.
  3. **Lab Orders** — create order from test catalogue, prioritize, see **all of this patient's current and past orders**, open selected order, statuses, sample/recollection progress and related released report link.
  4. **Reports** — list released reports, view details and download PDF; display relevant lab-result trends where simple.
  5. **Prescription** — create/view prescribed medicines and written instructions; **no pharmacy module**.
  6. **History** — internal longitudinal medical summary, allergies, medications, previous consultations, diagnoses, prescriptions, prior lab results, previous visits, source/timestamps.

### Lab Coordinator — `/lis/coordinator`
- **Dashboard:** New/unassigned, assigned/processing, awaiting technical review, pending reviewer assignment, held, released counts; priority indicators.
- **Incoming Orders:** List/search/filter/sort orders; assign/reassign technician; view tests and specimen needs.
- **Technician Workload:** Technician name, assigned active orders, current status, worklist, available/busy flag (simple toggle or inferred workload).
- **Review Assignments:** Unassigned review cases; assign/reassign pathologist and see pending case counts; no clinical approve button.

### Lab Technician — `/lis/technician`
- **Dashboard / My Orders:** Assigned orders with priorities and statuses.
- **Sample Collection:** Patient identity check; per-specimen label generation and printing; collection confirmation.
- **Sample Processing:** Scan barcode, receive, accept/reject with reason, select compatible analyser, update loading/processing states; show QC/instrument connectivity.
- **Results:** Imported measurements, mapping status, QC/flag status, technical review action, submit for authorization.
- **Repeat Tests:** Rerun request/history; recollection list and replacement specimen workflow.

### Pathologist — `/lis/reviewer`
- **Dashboard / Review Queue:** Only assigned cases by default, with critical and flagged cases prominent; pending/held/completed tabs.
- **Case Review:** All results on that report, reference ranges and instrument flags, QC and technical review status, relevant medical/lab history; approve/release, hold with reason, request rerun.
- **Reports:** Reviewer-signed report history and versions, PDF view.

## 6. Patient history and ABHA: simple now, extensible later

### Internal hospital history — implement fully

- Use the hospital-assigned **UHID** as the durable local patient identifier. Every appointment/OPD visit gets its own **Visit ID**, every lab order its own **Order ID**, every physical specimen its own **Sample ID**.
- Save prior visits, clinical notes, problem/diagnosis summaries, allergies, medicines/prescriptions, lab orders and **released** lab reports so the treating doctor can view them in `Patient Details > History`.
- Keep previous records intact; make appropriate amendments auditable. Provide straightforward chronological history and basic filtering.
- **Patient access restrictions:** Receptionists see demographic/appointment history only; nurses see relevant history for patients in their care; doctors see relevant records for authorized patients; coordinator sees order-related metadata; technicians see only lab/collection-relevant information for assigned orders; pathologists see relevant prior lab and clinical context for assigned review cases.

### ABHA — explicitly **not a live integration** in v1

- Show an **optional ABHA field/status** on receptionist registration and in patient overview (mask identifier in routine views). An entered number is `UNVERIFIED`; it is **never labeled “verified” or “linked”** unless a future real ABDM verification workflow succeeds.
- Show a read-only `External Health Records (ABDM)` section in the doctor **History** tab with label **“Not connected — future integration”**. **Do not simulate retrieval** of external records, pretend to request consent, or suggest that an ABHA number directly grants history access.
- Architect extension points for later consent-based ABDM flows: identity verification/linking, HIP/HIU, consent manager, FHIR records. But implement **internal hospital history only** in this version. Patients without ABHA must be fully supported.

## 7. Basic reference data and forms

- **Departments:** General Medicine and at least one additional example OPD department; doctor-to-department assignment seeded.
- **Lab Test Catalogue:** CBC, Blood Glucose, Lipid Profile, etc. Each test stores display name, local test code, optional verified LOINC code, specimen/container type, compatible analyser, expected result components, unit and **illustrative** reference interval. A catalogue entry can have multiple analyte components (e.g., CBC includes HGB, WBC, PLT). Do not invent authoritative medical coding mappings.
- **Doctor order form:** Patient/visit preselected, select multiple tests, priority, optional clinical context; show specimen requirements; confirmation and status tracking.
- **Sample labels:** Hospital name, patient name, UHID, unique sample ID/barcode, specimen/container and collection date/time; ensure readable printing.
- **Reports:** Patient identifiers, clinician/order, specimen(s), tests/analyte names, values, units, reference intervals, abnormal flags, collection/report times, authorized signatory, report ID/version; watermark sample reports as **DEMO / NOT FOR CLINICAL USE** in development data.

## 8. Status models and invariants

Implement these as validated backend state transitions; show human-readable badges.

- `opd_visit`: `SCHEDULED → CHECKED_IN → WAITING_FOR_NURSE → WAITING_FOR_DOCTOR → IN_CONSULTATION → COMPLETED`; allow `CANCELLED`/`NO_SHOW` from appropriate earlier stages. Not every visit needs a lab order.
- `lab_order`: `NEW → ASSIGNED → IN_PROGRESS → AWAITING_REVIEW → RELEASED`, plus `PARTIALLY_RESULTED`, `ON_HOLD`, `CANCELLED` as appropriate. Parent order rolls up child test/specimen states; a multi-test order cannot be declared completely released while required components remain outstanding.
- `specimen`: `AWAITING_COLLECTION → COLLECTED → RECEIVED → ACCEPTED → PROCESSING → PROCESSED`; alternative `REJECTED → RECOLLECTION_REQUESTED → (new specimen)`.
- `result_attempt`: `RECEIVED → TECHNICAL_REVIEW → PENDING_AUTHORIZATION → AUTHORIZED/RELEASED` or `QUARANTINED`, `HELD`, `RERUN_REQUESTED` as applicable. **Preserve all rerun attempts.**

Important invariants:
- Only doctors create clinical test requests.
- Only coordinator assigns the lead technician and report reviewer.
- Only assigned technicians collect/process orders; coordinator can reassign safely with audit trail.
- Machine result must match a known sample, expected analyte and valid analyser mapping.
- A failed QC / unmatched barcode / suspicious conflicting result cannot become a final report.
- Only assigned authorized reviewer can release or hold a case.
- No released report may be silently edited; corrected reports require new versions and clear amendment audit.
- Every clinical/lab mutation and sensitive history access must be auditable.
- Critical-result communication is separate from ordinary report-release status.

## 9. Suggested relational database model

Use normalized tables with foreign keys, indexes and meaningful uniqueness/validation. Suggested names (adapt if justified):

- `users` (role, identity, hashed password, active flag; no public staff CRUD UI)
- `departments`, `doctor_departments`
- `patients` (UHID, demographics, optional unverified ABHA value/status)
- `appointments`, `opd_visits`, `vitals`, `consultations`, `prescriptions`
- `medical_history`, `allergies` (or comparably normalized history entities)
- `lab_test_catalogue`, `lab_test_components`, `analyser_test_mappings`
- `lab_orders`, `lab_order_items`, `lab_technician_assignments`
- `specimens`, `specimen_events`, `recollection_requests`
- `analysers`, `analyser_messages`, `result_attempts`, `lab_result_components`
- `quality_control_events` (simple recorded QC status from simulator/interface)
- `lab_review_assignments`, `lab_review_decisions`, `lab_reports`, `lab_report_versions`
- `critical_notifications`, `audit_logs`

**Relationship guidelines:** One patient → many visits → many lab orders; one lab order → many ordered tests; one order → one or more physical specimens; each result component links to an order item + specimen + machine attempt; one order/report gets assigned to an authorized reviewer; reports and corrections have versions. A specimen may satisfy multiple ordered tests if the correct container/specimen type permits it. Do not equate patient, visit, order and specimen IDs.

Use transactions for assignment, sample acceptance/rejection, result ingestion and report release. Avoid race conditions when two coordinators/reviewers act simultaneously (optimistic locking or equivalent). Record actor and timestamp for important transitions.

## 10. API and integration behavior

Implement a coherent REST API grouped by domains (`/auth`, `/patients`, `/appointments`, `/visits`, `/consultations`, `/lab/orders`, `/lab/specimens`, `/lab/results`, `/lab/reviews`, `/lab/reports`, `/lab/analysers`). Document routes automatically via FastAPI OpenAPI.

Representative actions (not exhaustive):

```text
POST   /auth/login                  # secure authentication
POST   /auth/logout
GET    /auth/me
GET    /patients?search=...
POST   /patients
GET    /patients/{patient_id}
GET    /patients/{patient_id}/history
POST   /appointments
POST   /visits/{visit_id}/vitals
POST   /visits/{visit_id}/consultation
POST   /visits/{visit_id}/lab-orders
GET    /lab/orders?status=...
POST   /lab/orders/{id}/assign-technician
POST   /lab/orders/{id}/specimens
POST   /lab/specimens/{id}/collect
POST   /lab/specimens/{id}/receive
POST   /lab/specimens/{id}/accept
POST   /lab/specimens/{id}/reject
POST   /lab/results/{id}/technical-review
POST   /lab/reviews/{id}/assign
POST   /lab/reviews/{id}/approve
POST   /lab/reviews/{id}/hold
POST   /lab/reviews/{id}/request-rerun
GET    /lab/reports/{id}/pdf
POST   /internal/analyser/events   # service-to-service only
```

Do not trust client-supplied role or patient scope; derive permissions from authenticated backend identity and server-side relationships. Validate all inputs. Use clear error responses. Protect analyser ingest with a **service credential** and appropriate network controls (simulator never posts from a normal browser role).

### Example normalized simulated analyser message

```json
{
  "event_id": "event-demo-10001",
  "analyser_id": "HEM-01",
  "sample_id": "SMP1001",
  "observed_at": "2026-10-14T11:42:00+05:30",
  "qc_status": "PASS",
  "results": [
    { "analyte_code": "HGB", "value": 14.0, "unit": "g/dL", "flags": [] },
    { "analyte_code": "WBC", "value": 7500, "unit": "/uL", "flags": [] },
    { "analyte_code": "PLT", "value": 250000, "unit": "/uL", "flags": [] }
  ]
}
```

Use illustrative example values only. Implement idempotency by `(analyser_id, event_id)`; if a duplicate arrives, return a safe response without duplicating results. If sample/analyte mapping is wrong, quarantine rather than attaching it to a different patient.

## 11. UI/UX behavior

- Modern, clean hospital interface: white/light gray base, blue primary, restrained green/orange/red status colors; readable tables and form labels.
- Sidebar shows only this role's pages. Display user name/role, hospital branding placeholder, and logout.
- Search and filters for patient lists, lab order queues, priorities and statuses.
- Use helpful confirmation dialogs for rejects, reruns, holds, approval, and reassignments.
- Show inline errors, empty states, skeleton/loading states and success messages.
- Deep-link doctor dashboard lab items to **the relevant patient page**, not a separate doctor lab-orders route.
- Printed barcode labels and signed PDF reports must be legible.
- Do not show detailed clinical data in coordinator workload cards or receptionist dashboards.
- No analytics dashboards, staff management, complex scheduling, insurance, billing, or pharmacy screens beyond those explicitly requested.

## 12. Seed data and a realistic demonstration

Provide an executable seed script that makes the workflow easy to demo:

- Six-role login accounts, including receptionist, nurse, **2 doctors**, coordinator, **3 technicians**, **2 pathologists**.
- At least 10 fictional patients and **10 new lab orders** from OPD, distributed across technicians in a **4/3/3** workload example.
- Mix of routine/urgent orders, a patient with two required specimen tubes, an order awaiting collection, processing order, rejected/recollection case, pending review, held report, and released report.
- Several completed historical OPD visits with prior consultations, prescriptions, allergies and released lab results, so patient history genuinely works.
- Simulator scenarios for (a) normal CBC, (b) abnormal/flagged result needing review, (c) QC failure, (d) duplicate event, (e) unknown barcode, (f) requested rerun, (g) simulated critical-result alert. Clearly label all as **DEMO / NOT FOR CLINICAL USE**.
- A simple developer command/API script to advance a selected sample through the simulator lifecycle.

## 13. Tests and acceptance criteria

Write automated backend/API tests for at least:

1. Login/logout and correct role redirects.
2. Backend authorization: receptionist can't see consultation history; doctor can't release report; technician can't see another technician's assigned cases; pathologist can't approve another reviewer's case.
3. Existing patient lookup does not create duplicate UHID; new visit gets a new Visit ID.
4. Doctor orders tests **from patient details** and coordinator receives the order.
5. Coordinator can assign 10 orders among 3 technicians; workload counts update.
6. Multiple specimen requirements produce different barcoded sample IDs.
7. Sample rejection preserves original and creates a recollection task/new sample ID.
8. Analyser event matches specimen/test; duplicate event is idempotent; unknown barcode and failed QC are blocked from release.
9. Reruns preserve original and repeated result attempts.
10. Coordinator assigns pathologist; only assigned reviewer can approve/hold.
11. Only a released report is visible/downloadable as a final report to the authorized doctor.
12. Doctor dashboard order/report item routes to correct patient and selected lab tab.
13. Internal history shows real saved past visits, diagnoses, prescriptions and released reports; no fake ABDM fetching.
14. Critical result produces traceable alert/notification event.
15. Correct report timestamps, reviewer identity and audit history; released record is immutable except versioned amendment.

### User-acceptance walkthrough (must work end-to-end)

```text
Receptionist registers Rahul / books visit
→ Nurse records vitals
→ Doctor opens Rahul's patient page and orders CBC
→ Coordinator sees order and assigns Tech 2
→ Tech 2 verifies Rahul, prints barcode, collects and accepts sample
→ Tech 2 processes sample; auto-analyser simulator posts values
→ Tech 2 completes technical review
→ Coordinator assigns Pathologist 1
→ Pathologist 1 approves/releases report
→ Doctor dashboard shows “Report Available”
→ Doctor clicks it and lands on Rahul's patient page / report tab
→ Doctor reviews report and prior history, documents plan
```

## 14. Deliverables and execution instructions to Claude

1. **Implement the application**, not just a description. Create all frontend/backend source files, database schema/migrations, simulator, barcode generation, PDF reporting and seeded workflows.
2. Show a concise **project tree**, architecture summary, role/permission matrix, and important assumptions in `README.md`.
3. Provide `.env.example` (no real secrets), reproducible local setup commands, migration/seed commands, and how to run analyser simulation.
4. Run lint/type checks and automated tests where possible; fix errors before finishing. Show what actually passed and any tests you could not execute.
5. Do not add unrequested roles or modules. Keep the code modular enough to add semi-auto analysers and ABDM interoperability later, without building them now.
6. Do not claim compliance, hospital deployment readiness, ABHA verification or live analyser connectivity without real validation. Flag any safety-critical TODOs clearly.
7. Prioritize a **fully working, cohesive vertical slice** from OPD ordering to report release, then complete the remaining requested pages. Do not substitute static screenshots for connected functionality.

### Non-negotiable summary

**One login; six roles; no admin/billing/pharmacy/phlebotomist; lab coordinator assigns technicians and pathologists; technician handles collection and auto-analyser workflow; reviewer authorizes final reports; doctor orders and sees lab work only inside a patient's page; doctor dashboard links directly to that page; internal longitudinal patient history works; ABHA is a clearly marked future integration, not fake external-history access.**

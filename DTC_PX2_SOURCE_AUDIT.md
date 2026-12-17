# PX2 3.2 DTC reference audit

Research date: 3 November 2026. The user confirmed the 3.2 diesel. Model year,
transmission, market and fitted options have not been specified.

The public material reviewed does not establish an exhaustive, vehicle-matched
PX2 code catalogue. No total code count or complete module coverage is claimed.
At the research stage, firmware and the three production description CSVs were
unchanged. The subsequent requested additions are recorded below.

## Sources reviewed

| Source | Finding | Use |
| --- | --- | --- |
| [Ford-authored 2015–2016 Ranger ICA workshop copy](https://pdfcoffee.com/ford-ranger-px-mkii-workshop-manual-pdf-free.html) | Contains 3.2 PCM, 6R80, ABS, steering, cluster and other subsystem charts. Engine diagnosis also refers to separate PC/ED material. | Model-specific reference; the accessible copy does not establish complete coverage. |
| [Ford's Australian repair-information access page](https://www.ford.com.au/owners/vehicle-support/right-to-repair/) | Identifies the official repair-information access route. | Obtain the matching service information. |
| [Ford's workshop-information access guidance](https://www.ford.co.nz/owners/service/body-repair/) | Links the public Motorcraft subscription service for Australian/New Zealand service manuals and diagnostics. | Official route for remaining source documents; no subscription purchased. |
| [Ford 2015 diesel OBD summary](https://www.fordtechservice.dealerconnection.com/vdirs/diagnostics/pdf/DOBDSM1501.pdf) | Covers multiple diesel applications and engine sizes. | Supporting technical reference; shared 3.2 displacement alone does not establish PX2 applicability. |
| [Haynes Ranger code reference](https://uk.haynes.com/pages/odb-fault-codes-car-ford-ranger-2011-2025) | Lists 3.2 engines within a broader 2011–2025 range; some definitions require its product. | Additional reference, not a complete PX2-specific source. |

## Important distinction for the database

The workshop charts distinguish `B1319:11` from `B1319:15` for the automatic
shift interlock. A base-code-only description loses this distinction.

The Ford lookup initially used five-character base codes. The parser/display
already retains the failure-type byte. A more complete PX2 reference should
preserve module, full code, applicability and source, while keeping generic OBD
definitions separate. A document reference must also remain distinct from a
code observed on the user's vehicle.

The current `data/px2_confirmed_dtc_database.csv` is empty. The original 989 Ford
reference codes and 9,248 generic descriptions are not an exhaustive PX2 list.
Unknown descriptions do not prevent the reader from formatting received codes.

## Requested integration, 3 November 2026

Added `B1319` to the Ford base table (now 990 entries), plus a separate CSV with
six exact workshop references: `B1319:11`, `B1319:15`, `C0031:01`, `C0031:07`,
`U3000:41` and `U3000:49`. The relevant workshop sections are 307-05, 206-09 and
211-02B respectively. These additions retain `FORD_REFERENCE` attribution;
none was promoted to `PX2_CONFIRMED`.

The firmware now checks exact failure-type references before Ford/generic base
fallbacks, after any confirmed PX2 base description. Generic emissions OBD uses
its own generic-only lookup. Original raw DTC and status bytes are unchanged.
The existing 9,248 generic entries remain intact. This adds the reviewed examples
without asserting completeness or applicability to every PX2 configuration.

## Remaining work for completeness

- Identify the model year/build range and transmission.
- Obtain matching workshop, powertrain/emissions diagnostic and module charts.
- Check every module in the existing 14-module profile and any fitted modules
  beyond that profile; retain unsupported/missing coverage explicitly.
- Review definitions, failure types and reuse terms before importing data.

The internal research cache is under `.pio/px2-dtc-research/`. Regex matches from
the mixed workshop text include connector identifiers that resemble DTCs; they
must not be imported as a verified code list or presented as a DTC total.

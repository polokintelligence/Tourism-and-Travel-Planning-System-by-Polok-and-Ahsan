# Tourism and Travel Planning System

A C++ console application that plans a trip inside Bangladesh within the traveler's budget, from destination to digital ticket.

Software Development I · Northern University Bangladesh · Department of CSE · December 2026

| Name | Student ID |
|---|---|
| Gazani Mahamud Polok | 41230301403 |
| Ahsanur Zaman | 41220300383 |

## Demonstration

<table>
  <tr>
    <td align="center"><img src="01-main-menu.png" width="420"><br><sub>Main menu</sub></td>
    <td align="center"><img src="02-step1-details.png" width="420"><br><sub>Step 1 - Details, location and budget</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="03-step3-destinations.png" width="420"><br><sub>Step 3 - Places within the budget</sub></td>
    <td align="center"><img src="04-step4-overview.png" width="420"><br><sub>Step 4 - Destination overview</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="05-step6-hotel-food.png" width="420"><br><sub>Step 6 - Hotel, stay and food</sub></td>
    <td align="center"><img src="06-step7-activities.png" width="420"><br><sub>Step 7 - Activities</sub></td>
  </tr>
  <tr>
    <td align="center"><img src="07-step8-cost-breakdown.png" width="420"><br><sub>Step 8 - Cost breakdown and budget check</sub></td>
    <td align="center"><img src="08-step12-ticket.png" width="420"><br><sub>Step 12 - Digital trip ticket</sub></td>
  </tr>
</table>

## Run

```bash
g++ -std=c++11 -o TestProject.exe main.cpp
./TestProject.exe
```

Only `main.cpp` is compiled; it includes the other files.

## Files

`main.cpp` · `Steps.cpp` (12 steps) · `Database.cpp` (data) · `PlaceInfo.cpp` (classes, costs) · `UserInput.cpp` (helpers)

Built with C++11 and the Standard Library. No database; bookings are saved to `bookings.txt` and tickets to `ticket_<ID>.txt`. Prices and reviews are sample data.

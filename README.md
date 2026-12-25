# Tourism and Travel Planning System

A C++ console application that plans a trip inside Bangladesh within the traveler's budget, from destination to digital ticket.

**Flow:** Details → Destination → Hotel & Food → Activities → Cost → Ticket

Software Development I · Northern University Bangladesh · Department of CSE · December 2026

| Name | Student ID |
|---|---|
| Gazani Mahamud Polok | 41230301403 |
| Ahsanur Zaman | 41220300383 |

## Features
- Suggests places within your budget
- Hotel, stay, food and activity selection
- Cost breakdown with budget check
- Digital trip ticket saved to a file

## Technologies
C++11 · Standard Library · Object-Oriented Programming · File Handling

## Demonstration

### 1. Main menu
![Main menu](screenshots/01-main-menu.png)

### 2. Step 1 - Details, location and budget
![Step 1](screenshots/02-step1-details.png)

### 3. Step 3 - Places within the budget
![Step 3](screenshots/03-step3-destinations.png)

### 4. Step 4 - Destination overview
![Step 4](screenshots/04-step4-overview.png)

### 5. Step 6 - Hotel, stay and food
![Step 6](screenshots/05-step6-hotel-food.png)

### 6. Step 7 - Activities
![Step 7](screenshots/06-step7-activities.png)

### 7. Step 8 - Cost breakdown and budget check
![Step 8](screenshots/07-step8-cost-breakdown.png)

### 8. Step 12 - Digital trip ticket
![Step 12](screenshots/08-step12-ticket.png)

## Run

Requires a g++ compiler with C++11 support.

```bash
g++ -std=c++11 -o TestProject.exe main.cpp
./TestProject.exe
```

Only `main.cpp` is compiled; it includes the other files.

## Files

`main.cpp` · `Steps.cpp` (12 steps) · `Database.cpp` (data) · `PlaceInfo.cpp` (classes, costs) · `UserInput.cpp` (helpers)

Built with C++11 and the Standard Library. No database; bookings are saved to `bookings.txt` and tickets to `ticket_<ID>.txt`. Prices and reviews are sample data.

## Future Improvements
- Graphical interface
- Database storage
- Real-time prices and reviews

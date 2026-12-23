// Tourism and Travel Planning System - Bangladesh (C++ course project)
//
// Files:
//   main.cpp               - starts the program
//   Steps.cpp              - the 12 steps and menus
//   Database.cpp           - all places, cities and agencies
//   PlaceInfo.cpp          - Destination, Transport, Agency, TripPlan, Booking
//   UserInput.cpp          - helpers (input, money, distance, dates)
//
// Build:  g++ -std=c++11 -o TestProject.exe main.cpp

#include "Steps.cpp"

int main() {
    TravelSystem app;
    app.run();
    return 0;
}

// Steps.cpp - the 12-step trip planning flow and menus
#ifndef STEPS_CPP
#define STEPS_CPP

#include "Database.cpp"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

using namespace std;

// Controls the whole 12-step flow.
// Rule: once the budget is set, only options that still fit the budget are shown.
class TravelSystem {
public:
    void run();

private:
    Database       db;
    BookingManager bookings;
    TripPlan       plan;
    vector<const Transport*> transportOptions;   // the modes that suit this trip

    // Main menu actions
    void planTrip();
    void findBooking();

    // The steps
    void step1_Profile();
    int  step2_3_ChooseDestination();       // returns destination index, -1 = cancel
    bool step4_Overview();                  // false = pick another destination
    void step5_Transport();
    void step6_StayAndFood();
    void step7_Activities();
    int  step8_CostCheck();                 // 0 continue, 1 other destination, 2 cancel
    void step9_to_12_Finish();
    int  step10_Agencies(TripPlan& agencyPlan);   // agency index, -1 self, -2 cancel
    bool step11_Payment(Date& visitDate);
    string buildTicket(const Booking& b, const TripPlan& p, const Agency* a) const;

    // Helpers
    const City& home() const { return db.cities[plan.user.cityIndex]; }
    void   setDestination(int index);
    void   showEmergencyInfo() const;
    double minimumStayCost() const;         // cheapest stay + food after transport
    double budgetAfterTransport() const;
    double budgetAfterStayAndFood() const;
};

const string EMERGENCY = "999 (Police / Fire / Ambulance), 16263 (Health helpline)";

// number -> text, so it can be joined with other text using +
string num(long long n) { return util::intToStr(n); }

// ---- small helper types and functions used for sorting (std::sort needs a "which comes first" function)

struct DestinationRow {          // one destination in the Step 3 list
    int    idx;                  // position in db.destinations
    double km;                   // road distance from home
    double est;                  // cheapest possible cost of the trip
};
bool nearer(const DestinationRow& a, const DestinationRow& b) {
    return a.km < b.km;
}

struct AgencyQuote {             // one agency package with its price
    int      agency;             // position in db.agencies
    TripPlan p;
};
bool cheaperPackage(const AgencyQuote& a, const AgencyQuote& b) {
    return a.p.total() < b.p.total();
}

struct TransportCost {           // one transport mode with its one-way cost for the whole group
    const Transport* mode;
    double           cost;
};
bool cheaperMode(const TransportCost& a, const TransportCost& b) {
    return a.cost < b.cost;
}

// Puts the transport modes in order, cheapest first (one-way cost for the whole group)
void sortCheapestFirst(vector<const Transport*>& modes, int travelers, double km) {
    vector<TransportCost> list;
    for (size_t i = 0; i < modes.size(); ++i) {
        TransportCost item;
        item.mode = modes[i];
        item.cost = modes[i]->oneWayCost(travelers, km);
        list.push_back(item);
    }
    sort(list.begin(), list.end(), cheaperMode);
    for (size_t i = 0; i < modes.size(); ++i) modes[i] = list[i].mode;
}

// true if the number is already inside the list
bool isInList(const vector<int>& list, int value) {
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i] == value) return true;
    return false;
}

// ======================================================== MAIN MENU

void TravelSystem::run() {
    util::header("TOURISM & TRAVEL PLANNING SYSTEM - BANGLADESH");
    cout << "\n  Plan a trip to " << db.destinations.size() << " famous places across all 8 divisions.\n";

    while (true) {
        cout << "\n  MAIN MENU\n\n"
             << "  1. Plan a new trip\n"
             << "  2. Find a booking by ID\n"
             << "  3. Exit\n";
        int c = util::readInt("\n  Choose (1-3): ", 1, 3);
        if (c == 1)      planTrip();
        else if (c == 2) findBooking();
        else {
            cout << "\n  Thank you for using the Travel Planner. Have a safe journey!\n\n";
            return;
        }
    }
}

void TravelSystem::planTrip() {
    plan = TripPlan();
    step1_Profile();

    while (true) {
        int idx = step2_3_ChooseDestination();
        if (idx < 0) { cout << "\n  Trip planning cancelled.\n"; return; }
        setDestination(idx);
        if (!step4_Overview()) continue;            // user wants another place

        step5_Transport();
        step6_StayAndFood();
        step7_Activities();

        int r = step8_CostCheck();
        if (r == 2) { cout << "\n  Trip planning cancelled.\n"; return; }
        if (r == 1) continue;
        break;
    }
    step9_to_12_Finish();
}

void TravelSystem::setDestination(int index) {
    plan.dest = &db.destinations[index];
    plan.home = home();
    plan.km = plan.dest->roadKmFrom(plan.home);
    transportOptions = buildTransportOptions(*plan.dest, plan.home, plan.km);
    plan.transport = transportOptions[0];
    plan.hotelTier = -1;
    plan.nights = 0;
    plan.mealsAtHotel = false;
    plan.dayFood = 0;
    plan.activities.clear();
    plan.discount = 0;
}

void TravelSystem::showEmergencyInfo() const {
    cout << "\n";
    util::field(cout, "Hospital", plan.dest->hospital);
    util::field(cout, "Emergency", EMERGENCY);
}

// The least the rest of the trip can cost after transport:
// 1 night in the cheapest hotel if the trip is long, plus restaurant meals.
// A short day trip can cost nothing extra (own food).
double TravelSystem::minimumStayCost() const {
    int t = plan.user.travelers;
    int nights = 0;
    if (plan.dest->suggestedNights(plan.km) > 0) nights = 1;
    if (nights == 0) return 0;
    return plan.dest->hotelPrice[0] * plan.rooms() * nights + RESTAURANT_RATE * t * (nights + 1);
}

double TravelSystem::budgetAfterTransport() const {
    return plan.user.budget - plan.transportCost() - plan.extraLegCost();
}

double TravelSystem::budgetAfterStayAndFood() const {
    return budgetAfterTransport() - plan.stayCost() - plan.foodCost();
}

// ============================================== STEP 1 - USER PROFILE

void TravelSystem::step1_Profile() {
    util::section("STEP 1 OF 12 - YOUR DETAILS, LOCATION, BUDGET & TRAVELERS");
    User& u = plan.user;

    u.name = util::readLine("  Your name: ");

    while (true) {
        u.phone = util::readLine("  Phone number (11 digits, e.g. 017XXXXXXXX): ");
        bool ok = u.phone.size() == 11 && u.phone[0] == '0' && u.phone[1] == '1';
        for (size_t i = 0; ok && i < u.phone.size(); ++i)
            if (!isdigit((unsigned char)u.phone[i])) ok = false;
        if (ok) break;
        cout << "  [!] Enter an 11-digit Bangladeshi mobile number starting with 01.\n";
    }

    // Where from: first the division, then a district inside it (all 64 districts)
    const string DIVISIONS[8] = {"Dhaka", "Chattogram", "Sylhet", "Khulna",
                                        "Rajshahi", "Barishal", "Rangpur", "Mymensingh"};
    cout << "\n  Where are you travelling from?\n\n";
    for (int i = 0; i < 8; ++i) {
        cout << "  " << i + 1 << ". " << left << setw(16) << DIVISIONS[i];
        if (i % 4 == 3) cout << "\n";
    }
    int divisionChoice = util::readInt("\n  Choose your division (1-8): ", 1, 8);
    string division = DIVISIONS[divisionChoice - 1];

    vector<int> districts;
    for (size_t i = 0; i < db.cities.size(); ++i)
        if (db.cities[i].division == division) districts.push_back((int)i);

    cout << "\n  Districts in " << division << " division:\n\n";
    for (size_t i = 0; i < districts.size(); ++i) {
        cout << "  " << right << setw(2) << i + 1 << ". " << left << setw(19) << db.cities[districts[i]].name;
        if (i % 3 == 2 || i + 1 == districts.size()) cout << "\n";
    }
    int districtCount = districts.size();
    int dc = util::readInt("\n  Choose your district (1-" + num(districtCount) + "): ", 1, districtCount);
    u.cityIndex = districts[dc - 1];
    cout << "\n";

    u.travelers = util::readInt("  Number of travelers (1-20): ", 1, 20);
    u.budget = util::readDouble("  Total budget for the whole group in BDT: ", 500, 10000000);

    Date today = util::today();
    while (true) {
        string s = util::readLine("  Travel date (DD/MM/YYYY): ");
        stringstream ss(s);
        Date d = {0, 0, 0};
        char slash1 = 0, slash2 = 0;
        char extra;
        if (!(ss >> d.d >> slash1 >> d.m >> slash2 >> d.y) || slash1 != '/' || slash2 != '/' ||
            (ss >> extra) || !util::isValid(d)) {
            cout << "  [!] Not a valid date. Use DD/MM/YYYY, for example 20/12/2026\n";
            continue;
        }
        int diff = util::daysBetween(today, d);
        if (diff < 1)   { cout << "  [!] Travel date must be after today.\n"; continue; }
        if (diff > 365) { cout << "  [!] Please choose a date within the next 12 months.\n"; continue; }
        u.travelDate = d;
        break;
    }

    cout << "\n  Hello " << u.name << "! Your profile:\n\n";
    util::field(cout, "From", home().name + " district, " + home().division + " division");
    util::field(cout, "Travelers", num(u.travelers));
    util::field(cout, "Budget", util::money(u.budget) + " total (" +
                                util::money(u.budget / u.travelers) + " per person)");
    util::field(cout, "Travel date", util::toString(u.travelDate));
}

// ================================= STEP 2 & 3 - AREA, FILTER, SELECT

int TravelSystem::step2_3_ChooseDestination() {
    const string TYPES[] = {"Beach", "Heritage", "Nature"};
    const City& h = home();

    while (true) {
        util::section("STEP 2 OF 12 - CHOOSE TOUR AREA");
        cout << "  1. Near me (" << h.division << " division)\n"
             << "  2. Whole Bangladesh\n";
        int scope = util::readInt("\n  Choose area (1-2): ", 1, 2);

        // only offer the types that really exist in the chosen area
        vector<string> types;
        for (int t = 0; t < 3; ++t)
            for (size_t i = 0; i < db.destinations.size(); ++i) {
                const Destination& d = db.destinations[i];
                if (d.type == TYPES[t] && (scope == 2 || d.division == h.division)) {
                    types.push_back(TYPES[t]);
                    break;
                }
            }

        string type = "All";
        if (types.size() > 1) {
            cout << "\n  0. All";
            for (size_t i = 0; i < types.size(); ++i) cout << "   " << i + 1 << ". " << types[i];
            cout << "\n";
            int typeCount = types.size();
            int c = util::readInt("\n  Choose type of place (0-" + num(typeCount) + "): ", 0, typeCount);
            if (c > 0) type = types[c - 1];
        }

        vector<DestinationRow> ok;
        DestinationRow cheapestOver = { -1, 0, 0 };
        int hidden = 0;
        for (size_t i = 0; i < db.destinations.size(); ++i) {
            const Destination& d = db.destinations[i];
            if (scope == 1 && d.division != h.division) continue;
            if (type != "All" && d.type != type) continue;
            DestinationRow r;
            r.idx = i;
            r.km  = d.roadKmFrom(h);
            r.est = minimumEstimate(d, h, plan.user.travelers);
            if (r.est <= plan.user.budget) ok.push_back(r);
            else {
                ++hidden;
                if (cheapestOver.idx < 0 || r.est < cheapestOver.est) cheapestOver = r;
            }
        }
        // nearest places first
        sort(ok.begin(), ok.end(), nearer);

        util::section("STEP 3 OF 12 - DESTINATIONS WITHIN YOUR BUDGET");

        if (ok.empty() && hidden == 0) {
            cout << "  No places match this area and type. Please search again.\n";
            continue;
        }

        if (ok.empty()) {
            cout << "  [!] Your budget of " << util::money(plan.user.budget)
                 << " is insufficient for any place here.\n"
                 << "      Cheapest: " << db.destinations[cheapestOver.idx].name << " needs "
                 << util::money(cheapestOver.est) << " (short by "
                 << util::money(cheapestOver.est - plan.user.budget) << ").\n\n"
                 << "  1. Search again (other area / type)\n"
                 << "  2. Increase my budget\n"
                 << "  3. Cancel trip\n";
            int ch = util::readInt("\n  Choose (1-3): ", 1, 3);
            if (ch == 3) return -1;
            if (ch == 2) plan.user.budget = util::readDouble("  New total budget in BDT: ", plan.user.budget, 10000000);
            continue;
        }

        cout << "  Budget " << util::money(plan.user.budget) << " for " << plan.user.travelers
             << " traveler(s). These places fit your budget:\n\n";
        cout << "  " << left << setw(5) << "No" << setw(26) << "Destination" << setw(13) << "District"
             << setw(10) << "Type" << right << setw(10) << "Distance" << "\n\n";
        for (size_t i = 0; i < ok.size(); ++i) {
            const Destination& d = db.destinations[ok[i].idx];
            string distanceText;
            if (d.district == h.name) distanceText = "Local";
            else                      distanceText = num((int)(ok[i].km + 0.5)) + " km";
            cout << "  " << left << setw(5) << (num(i + 1) + ".")
                 << setw(26) << d.name << setw(13) << d.district << setw(10) << d.type
                 << right << setw(10) << distanceText << "\n";
        }
        if (hidden > 0)
            cout << "\n  (" << hidden << " more place(s) are over your budget and not shown.)\n";

        int okCount = ok.size();
        int c = util::readInt("\n  Select destination (1-" + num(okCount) +
                              ", 0 = search again): ", 0, okCount);
        if (c == 0) continue;
        return ok[c - 1].idx;
    }
}

// =================================================== STEP 4 - OVERVIEW

bool TravelSystem::step4_Overview() {
    const Destination& d = *plan.dest;
    util::section("STEP 4 OF 12 - DESTINATION OVERVIEW: " + d.name);

    string distance;
    if (d.district == plan.home.name) distance = "in your own district";
    else                              distance = num((int)(plan.km + 0.5)) + " km from " + plan.home.name;
    util::field(cout, "Location", d.district + ", " + d.division + "  |  " + d.type + "  |  " + distance);
    util::field(cout, "About", d.famousFor);
    cout << "\n";                                        // small gaps group related lines
    util::field(cout, "Weather", d.weather);

    int month = plan.user.travelDate.m;
    string monthNote;
    if (d.isGoodMonth(month)) monthNote = util::monthName(month) + " is a good time";
    else                      monthNote = "[!] " + util::monthName(month) + " is outside the best time";
    util::field(cout, "Best time", d.bestTimeText + " - " + monthNote);
    cout << "\n";
    util::field(cout, "Safety", num(d.safetyStars) + "/5 - " + d.safetyRecord);

    ostringstream rating;
    rating << fixed << setprecision(1) << d.averageRating() << "/5 (sample reviews)";
    util::field(cout, "Reviews", rating.str());
    for (size_t i = 0; i < d.reviews.size(); ++i)
        util::field(cout, "", "\"" + d.reviews[i].text + "\" - " + d.reviews[i].author);
    cout << "\n";
    util::field(cout, "Tip", d.tip);
    if (!d.extraLeg.empty())
        util::field(cout, "Extra journey", d.extraLeg + " (" + util::money(d.extraLegCost) +
                                           " per person each way)");
    showEmergencyInfo();

    cout << "\n  1. Continue with " << d.name << "\n"
         << "  2. Choose another destination\n";
    return util::readInt("\n  Choose (1-2): ", 1, 2) == 1;
}

// ================================================== STEP 5 - TRANSPORT

void TravelSystem::step5_Transport() {
    util::section("STEP 5 OF 12 - TRANSPORT: " + plan.home.name + " -> " + plan.dest->name);
    int t = plan.user.travelers;

    // keep only modes that leave enough money for the cheapest stay and food
    vector<const Transport*> fit;
    for (size_t i = 0; i < transportOptions.size(); ++i) {
        double roundTrip = transportOptions[i]->oneWayCost(t, plan.km) * 2 + plan.extraLegCost();
        if (roundTrip + minimumStayCost() <= plan.user.budget) fit.push_back(transportOptions[i]);
    }
    if (fit.empty()) fit.push_back(transportOptions[0]);   // cannot happen: place passed the budget filter

    // cheapest first
    sortCheapestFirst(fit, t, plan.km);

    // one line per option: total for the whole group, going and coming back
    cout << "  Cost for " << t << " traveler(s), round trip:\n\n";
    for (size_t i = 0; i < fit.size(); ++i) {
        const Transport& tr = *fit[i];
        cout << "  " << i + 1 << ". " << left << setw(18) << tr.name()
             << setw(13) << util::money(tr.oneWayCost(t, plan.km) * 2)
             << setw(23) << (util::hoursText(tr.hours(plan.km)) + " each way")
             << tr.note() << "\n";
    }
    if (!plan.dest->extraLeg.empty())
        cout << "\n  Plus " << plan.dest->extraLeg << ": " << util::money(plan.dest->extraLegCost)
             << " per person each way (added automatically).\n";
    if (fit.size() < transportOptions.size())
        cout << "\n  (" << transportOptions.size() - fit.size() << " more option(s) are over your budget and not shown.)\n";

    if (fit.size() == 1) {
        plan.transport = fit[0];
        cout << "\n  Only one option fits this trip, so " << fit[0]->name() << " is selected.\n";
    } else {
        int fitCount = fit.size();
        int c = util::readInt("\n  Choose transport (1-" + num(fitCount) + "): ", 1, fitCount);
        plan.transport = fit[c - 1];
    }

    cout << "\n  Transport total: " << util::money(plan.transportCost() + plan.extraLegCost())
         << "    Budget left: " << util::money(budgetAfterTransport()) << "\n";
}

// ============================================= STEP 6 - STAY AND FOOD

void TravelSystem::step6_StayAndFood() {
    const Destination& d = *plan.dest;
    util::section("STEP 6 OF 12 - HOTEL, STAY DURATION & FOOD");
    int t = plan.user.travelers;
    int rooms = plan.rooms();
    double moneyLeft = budgetAfterTransport();

    cout << "  Budget left: " << util::money(moneyLeft) << "\n";

    // hotel tiers that fit at least 1 night + restaurant food for 2 days
    vector<int> tiers;
    for (int i = 0; i < 3; ++i)
        if (d.hotelPrice[i] * rooms + RESTAURANT_RATE * t * 2 <= moneyLeft) tiers.push_back(i);

    bool ownDistrict = d.district == plan.home.name;
    if (ownDistrict) {
        // a place in your own district needs no hotel
        plan.hotelTier = -1;
        cout << "\n  " << d.name << " is in your own district, so this is a day trip (no hotel needed).\n";
    } else if (tiers.empty()) {
        plan.hotelTier = -1;
        cout << "\n  No hotel fits your remaining budget, so this is a day trip.\n";
    } else {
        if (t > 1) cout << "  Rooms needed: " << rooms << " (2 people per room)\n";
        int suggested = d.suggestedNights(plan.km);
        if (suggested > 0)
            cout << "  Suggested stay: " << suggested << " night(s)\n";

        cout << "\n  0. No hotel - day trip\n";
        for (size_t i = 0; i < tiers.size(); ++i) {
            int tier = tiers[i];
            cout << "  " << i + 1 << ". " << left << setw(22) << HOTEL_TIER_NAMES[tier]
                 << right << setw(12) << util::money(d.hotelPrice[tier] * rooms) << " per night";
            if (rooms > 1) cout << "  (" << rooms << " rooms x " << util::money(d.hotelPrice[tier]) << ")";
            cout << "\n";
        }
        if (tiers.size() < 3)
            cout << "\n  (" << 3 - tiers.size() << " hotel type(s) are over your budget and not shown.)\n";

        int tierCount = tiers.size();
        int c = util::readInt("\n  Choose hotel (0-" + num(tierCount) + "): ", 0, tierCount);
        if (c == 0) plan.hotelTier = -1;
        else        plan.hotelTier = tiers[c - 1];
    }

    if (plan.hotelTier >= 0) {
        double perNight = d.hotelPrice[plan.hotelTier] * rooms + RESTAURANT_RATE * t;
        int maxNights = (int)((moneyLeft - RESTAURANT_RATE * t) / perNight);
        if (maxNights > 14) maxNights = 14;
        if (maxNights < 1)  maxNights = 1;
        if (maxNights == 1) {
            plan.nights = 1;
            cout << "  Your budget fits 1 night, so the stay is set to 1 night.\n";
        } else {
            plan.nights = util::readInt("  How many nights? (1-" + num(maxNights) + " fit your budget): ",
                                        1, maxNights);
        }
    } else {
        plan.nights = 0;
        if (plan.km > 150)
            cout << "  [!] " << (int)(plan.km * 2 + 0.5)
                 << " km there and back in one day is very tiring.\n";
    }

    // ---- Food: with a hotel you choose hotel food or restaurants;
    //      on a day trip you choose restaurant meals, a light meal, or your own food.
    string forWho = num(t) + " person(s) x " + num(plan.days()) + " day(s)";
    double restaurant = RESTAURANT_RATE * t * plan.days();
    plan.mealsAtHotel = false;
    plan.dayFood = 0;

    if (plan.hotelTier < 0) {
        vector<int> fitFood;
        for (int i = 0; i < 3; ++i)
            if (DAY_FOOD_RATE[i] * t <= moneyLeft) fitFood.push_back(i);

        cout << "\n  Food for " << t << " person(s), day trip:\n\n";
        for (size_t i = 0; i < fitFood.size(); ++i)
            cout << "  " << i + 1 << ". " << left << setw(30) << DAY_FOOD_NAMES[fitFood[i]]
                 << util::money(DAY_FOOD_RATE[fitFood[i]] * t) << "\n";
        if (fitFood.size() == 1) {
            plan.dayFood = fitFood[0];
            cout << "\n  Only own food fits your budget, so it is selected.\n";
        } else {
            int foodCount = fitFood.size();
            int c = util::readInt("\n  Choose food (1-" + num(foodCount) + "): ", 1, foodCount);
            plan.dayFood = fitFood[c - 1];
        }
    } else {
        double hotelFood = HOTEL_FOOD_RATE[plan.hotelTier] * t * plan.days();
        bool hotelFoodFits = hotelFood <= moneyLeft - plan.stayCost();

        cout << "\n  Food for " << forWho << ":\n\n";
        if (hotelFoodFits) {
            cout << "  1. " << left << setw(30) << "Hotel food (3 meals a day)" << util::money(hotelFood) << "\n"
                 << "  2. " << left << setw(30) << "Eat at local restaurants" << util::money(restaurant) << "\n";
            int foodChoice = util::readInt("\n  Choose food (1-2): ", 1, 2);
            plan.mealsAtHotel = (foodChoice == 1);
        } else {
            cout << "  " << left << setw(33) << "Local restaurant meals" << util::money(restaurant)
                 << "   (hotel food is over your budget)\n";
        }
    }

    cout << "\n  Budget left: " << util::money(budgetAfterStayAndFood()) << "\n";
    showEmergencyInfo();
}

// =============================================== STEP 7 - ACTIVITIES

void TravelSystem::step7_Activities() {
    const Destination& d = *plan.dest;
    util::section("STEP 7 OF 12 - ACTIVITIES AT " + d.name);
    int t = plan.user.travelers;
    double moneyLeft = budgetAfterStayAndFood();

    // only activities the group can afford
    vector<int> fit;
    for (size_t i = 0; i < d.activities.size(); ++i)
        if (d.activities[i].pricePerPerson * t <= moneyLeft) fit.push_back((int)i);

    cout << "  Budget left: " << util::money(moneyLeft) << "\n\n";
    for (size_t i = 0; i < fit.size(); ++i) {
        const Activity& a = d.activities[fit[i]];
        string priceText = "Free";
        if (a.pricePerPerson > 0) priceText = util::money(a.pricePerPerson * t);
        string groupText = "";
        if (a.pricePerPerson > 0 && t > 1) groupText = "  for the group";
        cout << "  " << i + 1 << ". " << left << setw(34) << a.name << right << setw(12)
             << priceText << groupText << "\n";
    }
    if (fit.size() < d.activities.size())
        cout << "\n  (" << d.activities.size() - fit.size() << " activity(ies) are over your budget and not shown.)\n";

    cout << "\n  Nearby spots you can also visit: ";
    for (size_t i = 0; i < d.nearby.size(); ++i) {
        if (i > 0) cout << ", ";
        cout << d.nearby[i];
    }
    cout << "\n";

    if (fit.empty()) {
        plan.activities.clear();
        return;
    }

    while (true) {
        string s = util::readLine("\n  Enter activity numbers separated by spaces (e.g. 1 3), or 0 for none: ");
        stringstream ss(s);
        vector<int> chosen;
        int n;
        bool valid = true;
        while (ss >> n) {
            if (n == 0) continue;
            if (n < 1 || n > (int)fit.size()) { valid = false; break; }
            if (!isInList(chosen, fit[n - 1])) chosen.push_back(fit[n - 1]);
        }
        if (!valid || !ss.eof()) {
            cout << "  [!] Use numbers 1 to " << fit.size() << " only.\n";
            continue;
        }
        double cost = 0;
        for (size_t i = 0; i < chosen.size(); ++i) cost += d.activities[chosen[i]].pricePerPerson * t;
        if (cost > moneyLeft) {
            cout << "  [!] Those add up to " << util::money(cost) << " but only "
                 << util::money(moneyLeft) << " is left. Choose fewer.\n";
            continue;
        }
        plan.activities = chosen;
        break;
    }
    cout << "\n  Activities selected: " << plan.activities.size()
         << "    Cost: " << util::money(plan.activityCost()) << "\n";
}

// ======================================= STEP 8 - COST BREAKDOWN & CHECK

int TravelSystem::step8_CostCheck() {
    while (true) {
        util::section("STEP 8 OF 12 - COST BREAKDOWN & BUDGET CHECK");
        cout << "  " << plan.home.name << " -> " << plan.dest->name << "\n"
             << "  " << util::toString(plan.user.travelDate) << " to " << util::toString(plan.returnDate())
             << ",  " << plan.days() << " day(s) / " << plan.nights << " night(s),  "
             << plan.user.travelers << " traveler(s)\n\n";
        cout << plan.breakdownText();

        cout << "  " << left << setw(58) << "Your budget" << right << setw(18) << util::money(plan.user.budget) << "\n";
        cout << "  " << left << setw(58) << "Money left" << right << setw(18)
             << util::money(plan.user.budget - plan.total()) << "\n";
        cout << "  " << left << setw(58) << "Cost per person" << right << setw(18)
             << util::money(plan.total() / plan.user.travelers) << "\n";

        cout << "\n  [OK] Your trip fits your budget.\n\n"
             << "  1. Continue\n"
             << "  2. Change transport\n"
             << "  3. Change hotel / nights / meals\n"
             << "  4. Change activities\n"
             << "  5. Choose another destination\n"
             << "  6. Cancel trip\n";
        int c = util::readInt("\n  Choose (1-6): ", 1, 6);
        switch (c) {
            case 1: return 0;
            // later choices depend on the money left, so they are asked again
            case 2: step5_Transport(); step6_StayAndFood(); step7_Activities(); break;
            case 3: step6_StayAndFood(); step7_Activities(); break;
            case 4: step7_Activities(); break;
            case 5: return 1;
            default: return 2;
        }
    }
}

// ================================== STEP 10 - AGENCIES WITHIN BUDGET

int TravelSystem::step10_Agencies(TripPlan& agencyPlan) {
    util::section("STEP 10 OF 12 - TRAVEL AGENCIES WITHIN YOUR BUDGET");
    int t = plan.user.travelers;

    // transport options from cheapest to most expensive
    vector<const Transport*> sorted = transportOptions;
    sortCheapestFirst(sorted, t, plan.km);

    vector<AgencyQuote> all;
    for (size_t i = 0; i < db.agencies.size(); ++i) {
        const Agency& a = db.agencies[i];
        if (!a.covers(plan.dest->division)) continue;
        TripPlan q = plan;                                   // same place, people, nights, activities
        // budget agency -> cheapest transport, standard -> middle one, luxury -> most expensive
        size_t ti;
        if (a.tier == 0)      ti = 0;
        else if (a.tier == 1) ti = sorted.size() / 2;
        else                  ti = sorted.size() - 1;
        q.transport = sorted[ti];
        if (plan.nights > 0) q.hotelTier = a.tier;
        else                 q.hotelTier = -1;
        q.mealsAtHotel = q.hotelTier >= 0;                   // agencies include hotel food
        q.discount = a.discount;
        AgencyQuote qq;
        qq.agency = i;
        qq.p = q;
        all.push_back(qq);
    }
    sort(all.begin(), all.end(), cheaperPackage);

    if (all.empty()) {
        cout << "  No agency covers " << plan.dest->division << " division yet. Continuing as self-travel.\n";
        return -1;
    }

    vector<AgencyQuote> fit;
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].p.total() <= plan.user.budget) fit.push_back(all[i]);

    cout << "  Your budget: " << util::money(plan.user.budget)
         << "    Your own plan: " << util::money(plan.total()) << "\n"
         << "  Packages are for the same " << plan.nights << " night(s), " << t
         << " traveler(s) and your chosen activities.\n";

    if (fit.empty()) {
        const AgencyQuote& c = all[0];
        cout << "\n  [!] Your initial budget (" << util::money(plan.user.budget)
             << ") is insufficient for any agency package.\n"
             << "      Cheapest: " << db.agencies[c.agency].name << " at " << util::money(c.p.total())
             << " (short by " << util::money(c.p.total() - plan.user.budget) << ").\n\n"
             << "  1. Travel on my own instead\n"
             << "  2. Cancel trip\n";
        int ch = util::readInt("\n  Choose (1-2): ", 1, 2);
        if (ch == 1) return -1;
        return -2;
    }

    for (size_t i = 0; i < fit.size(); ++i) {
        const Agency& a = db.agencies[fit[i].agency];
        const TripPlan& q = fit[i].p;
        ostringstream rating;
        rating << fixed << setprecision(1) << a.rating;
        cout << "\n  " << i + 1 << ". " << a.name << "   (rating " << rating.str() << "/5)\n";
        util::field(cout, "   Office", a.office + "  |  " + a.phone);
        string hotelText = "no hotel";
        if (q.hotelTier >= 0) hotelText = HOTEL_TIER_NAMES[q.hotelTier] + " x " + num(q.nights) + " night(s)";
        util::field(cout, "   Package", q.transport->name() + " round trip, " + hotelText +
                        ", " + q.foodText() + ", your activities");
        util::field(cout, "   Includes", a.includes);
        util::field(cout, "   Price", util::money(q.total()) + " total (" + util::money(q.total() / t) +
                                      " per person), " + num((int)(a.discount * 100 + 0.5)) +
                                      "% agency discount");
        double save = plan.total() - q.total();
        string vs;
        if (save < 0)                                  vs = util::money(-save) + " more (higher-class package)";
        else if (q.hotelTier < plan.hotelTier)
                                                       vs = "You save " + util::money(save) + " (simpler package)";
        else                                           vs = "You save " + util::money(save);
        util::field(cout, "   Compared", vs);
    }
    if (fit.size() < all.size())
        cout << "\n  (" << all.size() - fit.size() << " more package(s) are over your budget and not shown.)\n";

    int fitCount = fit.size();
    int c = util::readInt("\n  Choose agency (1-" + num(fitCount) +
                          ", 0 = travel on my own instead): ", 0, fitCount);
    if (c == 0) return -1;
    agencyPlan = fit[c - 1].p;
    return fit[c - 1].agency;
}

// ====================================== STEP 11 - PAYMENT (CASH ON OFFICE)

bool TravelSystem::step11_Payment(Date& visitDate) {
    util::section("STEP 11 OF 12 - PAYMENT METHOD & OFFICE VISIT DATE");
    cout << "  1. Cash on Office (pay in cash at the agency office)\n"
         << "     Online payment is not available in this version.\n";
    util::readInt("\n  Choose payment method (1): ", 1, 1);

    // next working days (no Fridays) before the travel date
    Date today = util::today();
    vector<Date> options;
    for (int i = 1; i <= 10 && options.size() < 3; ++i) {
        Date d = util::addDays(today, i);
        if (util::daysBetween(d, plan.user.travelDate) < 1) break;
        if (util::dayOfWeek(d) != 5) options.push_back(d);
    }

    if (options.empty()) {
        visitDate = today;
        cout << "\n  Your trip is very soon - please pay at the office TODAY: " << util::toString(today) << "\n";
    } else {
        cout << "\n  Choose a date to visit the office and pay (closed on Friday):\n\n";
        for (size_t i = 0; i < options.size(); ++i)
            cout << "  " << i + 1 << ". " << util::toString(options[i]) << ",  10:00 AM - 6:00 PM\n";
        int optionCount = options.size();
        int c = util::readInt("\n  Choose date (1-" + num(optionCount) + "): ", 1, optionCount);
        visitDate = options[c - 1];
    }
    return util::readYesNo("\n  Confirm this booking?");
}

// ======================================== STEPS 9 to 12 - FINISHING

void TravelSystem::step9_to_12_Finish() {
    util::section("STEP 9 OF 12 - TRAVEL ON YOUR OWN OR THROUGH AN AGENCY");
    cout << "  1. Travel on my own (your plan: " << util::money(plan.total()) << ")\n"
         << "  2. Book through a travel agency (packages with group discounts)\n";
    int mode = util::readInt("\n  Choose (1-2): ", 1, 2);

    TripPlan finalPlan = plan;
    const Agency* agency = nullptr;
    Date visit = util::today();

    if (mode == 2) {
        int a = step10_Agencies(finalPlan);
        if (a == -2) { cout << "\n  Trip planning cancelled.\n"; return; }
        if (a >= 0) {
            agency = &db.agencies[a];
            if (!step11_Payment(visit)) { cout << "\n  Booking not confirmed. Nothing was saved.\n"; return; }
        } else {
            finalPlan = plan;
        }
    }

    // ---- create and save the booking
    Date today = util::today();
    Booking b;
    b.created     = util::toString(today);
    b.name        = plan.user.name;
    b.phone       = plan.user.phone;
    b.from        = plan.home.name;
    b.destination = plan.dest->name;
    b.travelDate  = util::toString(plan.user.travelDate);
    b.travelers   = plan.user.travelers;
    b.nights      = finalPlan.nights;
    b.total       = finalPlan.total();
    if (agency) {                      // agency is not 0, so an agency was chosen
        b.id          = bookings.nextId("TRV", today.y);
        b.method      = "Agency";
        b.agency      = agency->name;
        b.status      = "PENDING PAYMENT";
        b.officeVisit = util::toString(visit);
    } else {                           // agency is 0 (nullptr), so the user travels alone
        b.id          = bookings.nextId("SELF", today.y);
        b.method      = "Self-travel";
        b.agency      = "-";
        b.status      = "SELF-PLANNED";
        b.officeVisit = "-";
    }

    if (!bookings.save(b)) cout << "  [!] Could not write bookings.txt\n";

    if (agency) {
        util::section("BOOKING CONFIRMATION RECEIPT");
        util::field(cout, "Booking ID", b.id);
        util::field(cout, "Status", b.status);
        util::field(cout, "Agency", agency->name + ", " + agency->office + " (" + agency->phone + ")");
        util::field(cout, "Amount to pay", util::money(b.total) + " in cash");
        util::field(cout, "Office visit", b.officeVisit + ", 10:00 AM - 6:00 PM");
        util::field(cout, "Bring", "This booking ID and your NID / birth certificate");
        util::field(cout, "Note", "Booking is held until the visit date. Unpaid bookings are cancelled after it.");
    }

    // ---- STEP 12: ticket
    util::section("STEP 12 OF 12 - FINAL DIGITAL TICKET & TRIP SUMMARY");
    string ticket = buildTicket(b, finalPlan, agency);
    cout << ticket;
    string file = "ticket_" + b.id + ".txt";
    if (bookings.saveText(file, ticket))
        cout << "\n  Ticket saved to " << file << "\n";
    cout << "  Booking saved to bookings.txt - search it later with ID " << b.id << "\n";
}

string TravelSystem::buildTicket(const Booking& b, const TripPlan& p, const Agency* a) const {
    ostringstream os;
    const Destination& d = *p.dest;

    util::rule(os, '=');
    string title = "BANGLADESH TRAVEL PLANNER - DIGITAL TRIP TICKET";
    os << string(util::centerPad(title), ' ') << title << "\n";
    util::rule(os, '=');
    os << "\n";
    util::field(os, "Booking ID", b.id);
    util::field(os, "Status", b.status);
    util::field(os, "Issued", b.created);
    os << "\n";
    util::field(os, "Traveler", b.name + "  (" + b.phone + ")");
    util::field(os, "Group size", num(b.travelers) + " person(s)");
    util::field(os, "From -> To", p.home.name + " -> " + d.name + " (" + d.district + ", " + d.division + ")");
    util::field(os, "Departure", util::toString(p.user.travelDate));
    util::field(os, "Return", util::toString(p.returnDate()));
    util::field(os, "Duration", num(p.days()) + " day(s), " + num(p.nights) + " night(s)");
    util::field(os, "Transport", p.transport->name() + ", round trip (about " +
                                 util::hoursText(p.transport->hours(p.km)) + " each way)");
    if (!d.extraLeg.empty()) util::field(os, "Extra journey", d.extraLeg);
    string stayText = "No hotel (day trip)";
    if (p.hotelTier >= 0)
        stayText = HOTEL_TIER_NAMES[p.hotelTier] + ", " + num(p.rooms()) + " room(s) x " + num(p.nights) + " night(s)";
    util::field(os, "Stay", stayText);
    util::field(os, "Food", p.foodText());
    string acts;
    for (size_t i = 0; i < p.activities.size(); ++i) {
        if (i > 0) acts += ", ";
        acts += d.activities[p.activities[i]].name;
    }
    if (acts.empty()) acts = "None selected";
    util::field(os, "Activities", acts);
    os << "\n  COST\n\n" << p.breakdownText() << "\n";
    if (a) {
        util::field(os, "Agency", a->name);
        util::field(os, "Office", a->office + "  |  " + a->phone);
        util::field(os, "Payment", "Cash on Office - visit on " + b.officeVisit);
    } else {
        util::field(os, "Travel method", "Self-travel (pay as you go, no booking fee)");
    }
    os << "\n";
    util::field(os, "Best time", d.bestTimeText);
    util::field(os, "Safety", util::intToStr(d.safetyStars) + "/5 - " + d.safetyRecord);
    util::field(os, "Hospital", d.hospital);
    util::field(os, "Emergency", EMERGENCY);
    os << "\n";
    util::rule(os, '=');
    string bye = "Have a safe and happy journey, " + b.name + "!";
    os << string(util::centerPad(bye), ' ') << bye << "\n";
    util::rule(os, '=');
    return os.str();
}

// ========================================================= FIND BOOKING

void TravelSystem::findBooking() {
    util::section("FIND A BOOKING");
    string id = util::readLine("  Enter booking ID (e.g. TRV-2026-0001): ");
    Booking b;
    if (!bookings.find(id, b)) {
        cout << "  No booking found with ID " << id << ".\n";
        return;
    }
    cout << "\n";
    util::field(cout, "Booking ID", b.id);
    util::field(cout, "Status", b.status);
    util::field(cout, "Created", b.created);
    util::field(cout, "Name", b.name + " (" + b.phone + ")");
    util::field(cout, "Trip", b.from + " -> " + b.destination);
    util::field(cout, "Travel date", b.travelDate + ", " + num(b.nights) + " night(s)");
    util::field(cout, "Travelers", num(b.travelers));
    string methodText = b.method;
    if (b.agency != "-") methodText += " - " + b.agency;
    util::field(cout, "Method", methodText);
    util::field(cout, "Total", util::money(b.total));
    if (b.officeVisit != "-") util::field(cout, "Office visit", b.officeVisit);
    cout << "  Full ticket: ticket_" << b.id << ".txt\n";
}

#endif

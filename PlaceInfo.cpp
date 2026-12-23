// PlaceInfo.cpp - the data types: Destination, Transport, Agency, TripPlan (cost engine), Booking
#ifndef PLACEINFO_CPP
#define PLACEINFO_CPP

#include "UserInput.cpp"
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// A starting city the user can travel from
struct City {
    string name;
    string division;
    double lat;
    double lon;
    bool   hasRail;
    bool   hasAirport;
};

struct Review {
    string author;
    int    stars;      // 1..5
    string text;
};

struct Activity {
    string name;
    double pricePerPerson;   // 0 = free
};

// One tourist place with everything the planner needs to show about it
class Destination {
public:
    string id, name, district, division, type;    // type: Beach / Heritage / Nature
    double lat = 0, lon = 0;

    string famousFor;          // one line: why it is famous
    string weather;            // typical weather
    string bestTimeText;
    int    bestFrom = 1;       // best months, e.g. 11 .. 2 = Nov to Feb
    int    bestTo = 12;

    int    safetyStars = 3;    // 1..5
    string safetyRecord;       // what has happened there / safe or not
    string hospital;           // nearest hospital
    string tip;                // visitor suggestion

    bool   hasRail = false, hasAirport = false, hasLaunch = false;
    int    recommendedNights = 0;

    double hotelPrice[3] = {0, 0, 0};   // per room per night: budget / standard / luxury

    string extraLeg;           // e.g. ship to an island (empty if none)
    double extraLegCost = 0;   // per person, one way

    vector<Activity> activities;
    vector<string>   nearby;
    vector<Review>   reviews;

    double roadKmFrom(const City& c) const;
    bool   isGoodMonth(int month) const;
    double averageRating() const;
    int    suggestedNights(double roadKm) const;
};

// Straight-line (Haversine) distance x 1.3 is a fair estimate of road distance
// in Bangladesh. Very close places are given a minimum of 5 km.
double Destination::roadKmFrom(const City& c) const {
    double km = util::haversineKm(c.lat, c.lon, lat, lon) * 1.3;
    if (km < 5) km = 5;
    return km;
}

bool Destination::isGoodMonth(int month) const {
    return util::monthInRange(month, bestFrom, bestTo);
}

double Destination::averageRating() const {
    if (reviews.empty()) return 0;
    double sum = 0;
    for (size_t i = 0; i < reviews.size(); ++i) sum += reviews[i].stars;
    return sum / reviews.size();
}

// Long journeys need at least one night even if the place itself is a day visit
int Destination::suggestedNights(double roadKm) const {
    int n = recommendedNights;
    if (roadKm > 150 && n < 1) n = 1;
    return n;
}

// Base class - every transport mode works out its own fare and time.
// "= 0" means the function has no body here: each child class MUST write its own.
// (Inheritance + virtual functions = polymorphism)
class Transport {
protected:
    string name_;
    double speedKmh_;
public:
    Transport(const string& name, double speedKmh) {
        name_ = name;
        speedKmh_ = speedKmh;
    }

    string name() const { return name_; }

    // Cost for the WHOLE group, ONE way
    virtual double oneWayCost(int travelers, double km) const = 0;
    virtual double hours(double km) const { return km / speedKmh_; }
    virtual string note() const = 0;

    double perPersonOneWay(int travelers, double km) const {
        return oneWayCost(travelers, km) / travelers;
    }
};

class Bus : public Transport {
    bool ac_;
public:
    Bus(bool ac);
    double oneWayCost(int travelers, double km) const;
    string note() const;
};

class Train : public Transport {
public:
    Train();
    double oneWayCost(int travelers, double km) const;
    string note() const;
};

class Air : public Transport {
public:
    Air();
    double oneWayCost(int travelers, double km) const;
    double hours(double km) const;      // flight + airport time
    string note() const;
};

class Launch : public Transport {
public:
    Launch();
    double oneWayCost(int travelers, double km) const;
    string note() const;
};

// CNG / ride-share car: priced per vehicle (3 people each), not per person
class LocalRide : public Transport {
public:
    LocalRide();
    double oneWayCost(int travelers, double km) const;
    string note() const;
};

// City / local bus: very cheap, slow in traffic
class LocalBus : public Transport {
public:
    LocalBus();
    double oneWayCost(int travelers, double km) const;
    string note() const;
};

// Rickshaw: short rides only, priced per rickshaw (2 people each)
class Rickshaw : public Transport {
public:
    Rickshaw();
    double oneWayCost(int travelers, double km) const;
    string note() const;
};

// Which modes make sense between this city and this destination
vector<const Transport*> buildTransportOptions(const Destination& d, const City& home, double km);

// Fares are rough 2026 estimates: base fare + rate per km (per person).

// A Bus is a Transport: the name depends on AC / Non-AC, and the speed is 40 km/h.
Bus::Bus(bool ac) : Transport(ac ? "Bus (AC)" : "Bus (Non-AC)", 40) {
    ac_ = ac;
}
double Bus::oneWayCost(int travelers, double km) const {
    double perPerson;
    if (ac_) perPerson = 200 + 3.0 * km;
    else     perPerson = 100 + 1.8 * km;
    return perPerson * travelers;
}
string Bus::note() const {
    if (ac_) return "AC coach, reclining seats";
    return "No AC, basic seats";
}

Train::Train() : Transport("Train", 45) {}
double Train::oneWayCost(int travelers, double km) const {
    return (60 + 1.5 * km) * travelers;            // AC chair class
}
string Train::note() const { return "AC chair, book early"; }

Air::Air() : Transport("Air", 500) {}
double Air::oneWayCost(int travelers, double km) const {
    return (3200 + 4.5 * km) * travelers;
}
double Air::hours(double km) const { return 2.0 + km / speedKmh_; }   // +2 h check-in & transfer
string Air::note() const { return "Fastest, includes airport transfer"; }

Launch::Launch() : Transport("Launch (river)", 18) {}
double Launch::oneWayCost(int travelers, double km) const {
    return (500 + 4.0 * km) * travelers;           // shared cabin
}
string Launch::note() const { return "Overnight river trip, cabin"; }

LocalRide::LocalRide() : Transport("CNG / Ride-share", 50) {}
double LocalRide::oneWayCost(int travelers, double km) const {
    int vehicles = (travelers + 2) / 3;            // 3 passengers per vehicle
    return vehicles * (80 + 22.0 * km);
}
string LocalRide::note() const { return "Door to door, 3 people per vehicle"; }

LocalBus::LocalBus() : Transport("Local bus", 18) {}
double LocalBus::oneWayCost(int travelers, double km) const {
    return (10 + 2.0 * km) * travelers;            // city bus fare
}
string LocalBus::note() const { return "Cheapest, can be crowded"; }

Rickshaw::Rickshaw() : Transport("Rickshaw", 10) {}
double Rickshaw::oneWayCost(int travelers, double km) const {
    int rickshaws = (travelers + 1) / 2;           // 2 passengers per rickshaw
    return rickshaws * (30 + 18.0 * km);
}
string Rickshaw::note() const { return "Short trips, 2 people per rickshaw"; }

// One ready-made object for every transport mode. They are created once here,
// and the rest of the program only points to them (so no new / delete is needed).
const Rickshaw  RICKSHAW;
const LocalBus  LOCAL_BUS;
const LocalRide LOCAL_RIDE;
const Bus       BUS_NON_AC(false);
const Bus       BUS_AC(true);
const Train     TRAIN;
const Launch    LAUNCH;
const Air       AIR;

// Returns pointers to the modes that make sense for this distance and these two places.
// A Transport* can point to ANY child class (Bus, Train, Air ...) - that is polymorphism.
vector<const Transport*> buildTransportOptions(const Destination& d, const City& home, double km) {
    vector<const Transport*> v;
    if (km <= 8)                                            v.push_back(&RICKSHAW);
    if (km <= 60)                                           v.push_back(&LOCAL_BUS);
    if (km <= 60)                                           v.push_back(&LOCAL_RIDE);
    if (km > 60)                                            v.push_back(&BUS_NON_AC);
    if (km > 100)                                           v.push_back(&BUS_AC);
    if (km > 80 && d.hasRail && home.hasRail)               v.push_back(&TRAIN);
    if (km > 80 && d.hasLaunch && home.division == "Dhaka") v.push_back(&LAUNCH);
    if (km > 250 && d.hasAirport && home.hasAirport)        v.push_back(&AIR);
    if (v.empty())                                          v.push_back(&LOCAL_RIDE);
    return v;
}

// A travel agency that sells packages. tier decides what class of transport,
// hotel and meals the package uses; discount is their group/bulk saving.
struct Agency {
    string name;
    string office;
    string phone;
    string includes;
    double rating;              // out of 5
    int    tier;                // 0 budget, 1 standard, 2 luxury
    double discount;            // 0.15 = 15% cheaper than booking yourself
    vector<string> divisions;   // empty = works all over Bangladesh

    bool covers(const string& division) const {
        if (divisions.empty()) return true;
        for (size_t i = 0; i < divisions.size(); ++i)
            if (divisions[i] == division) return true;
        return false;
    }
};

// Fixed prices and names used by the cost engine (rough estimates)
const string HOTEL_TIER_NAMES[3] = {"Budget Guest House", "Standard Hotel", "Luxury Resort"};
const double HOTEL_FOOD_RATE[3]  = {600, 1000, 1800};   // hotel's 3 meals a day, per person, by hotel type
const double RESTAURANT_RATE     = 450;                 // local restaurant meals, per person per day
const string DAY_FOOD_NAMES[3]   = {"Local restaurant meals", "Light meal & snacks", "Own food (no cost)"};
const double DAY_FOOD_RATE[3]    = {450, 200, 0};       // day trip food choices, per person for the day

struct User {
    string name;
    string phone;
    int    cityIndex = 0;
    double budget = 0;
    int    travelers = 1;
    Date   travelDate = {1, 1, 2026};
};

// Everything the user picked + the cost engine
class TripPlan {
public:
    User   user;
    City   home;
    const Destination* dest = nullptr;
    double km = 0;                         // road distance one way

    const Transport* transport = nullptr;   // points to one of the ready-made transport objects
    int    hotelTier = -1;                 // -1 = no hotel (day trip)
    int    nights = 0;
    bool   mealsAtHotel = false;           // true = hotel food, false = local restaurants
    int    dayFood = 0;                    // day trip only: index into DAY_FOOD_NAMES
    vector<int> activities;                // indexes into dest->activities
    double discount = 0;                   // agency discount (0.12 = 12%)

    int    days() const  { return nights + 1; }
    int    rooms() const { return (user.travelers + 1) / 2; }   // 2 people per room
    Date   returnDate() const { return util::addDays(user.travelDate, nights); }

    double transportCost() const;          // main transport, round trip
    double extraLegCost() const;           // ship / boat etc., round trip
    double stayCost() const;
    double foodRate() const;               // per person per day
    double foodCost() const;
    string foodText() const;
    double activityCost() const;
    double subtotal() const;
    double discountAmount() const;
    double total() const;

    string breakdownText() const;          // the full cost table
};

// Cheapest sensible trip (cheapest transport, budget hotel if needed, basic food)
double minimumEstimate(const Destination& d, const City& home, int travelers);

double TripPlan::transportCost() const {
    if (!transport) return 0;
    return transport->oneWayCost(user.travelers, km) * 2;
}

double TripPlan::extraLegCost() const {
    if (!dest) return 0;
    return dest->extraLegCost * user.travelers * 2;
}

double TripPlan::stayCost() const {
    if (!dest || hotelTier < 0) return 0;
    return dest->hotelPrice[hotelTier] * rooms() * nights;
}

double TripPlan::foodRate() const {
    if (hotelTier < 0) return DAY_FOOD_RATE[dayFood];            // day trip
    if (mealsAtHotel) return HOTEL_FOOD_RATE[hotelTier];
    return RESTAURANT_RATE;
}

double TripPlan::foodCost() const {
    return foodRate() * user.travelers * days();
}

string TripPlan::foodText() const {
    if (hotelTier < 0) return DAY_FOOD_NAMES[dayFood];
    if (mealsAtHotel) return "Hotel food (3 meals a day)";
    return "Local restaurant meals";
}

double TripPlan::activityCost() const {
    double sum = 0;
    for (size_t i = 0; i < activities.size(); ++i)
        sum += dest->activities[activities[i]].pricePerPerson * user.travelers;
    return sum;
}

double TripPlan::subtotal() const {
    return transportCost() + extraLegCost() + stayCost() + foodCost() + activityCost();
}

double TripPlan::discountAmount() const { return subtotal() * discount; }
double TripPlan::total() const          { return subtotal() - discountAmount(); }

void line(ostringstream& os, const string& item, double amount) {
    os << "  " << left << setw(58) << item << right << setw(18) << util::money(amount) << "\n";
}

string TripPlan::breakdownText() const {
    ostringstream os;
    string t = util::intToStr(user.travelers);

    if (transport)
        line(os, "Transport: " + transport->name() + " (round trip)", transportCost());
    if (dest && dest->extraLegCost > 0)
        line(os, dest->extraLeg + " (round trip)", extraLegCost());
    if (hotelTier >= 0)
        line(os, "Stay: " + HOTEL_TIER_NAMES[hotelTier] + ", " + util::intToStr(rooms()) +
                 " room(s) x " + util::intToStr(nights) + " night(s)", stayCost());
    else
        line(os, "Stay: no hotel (day trip)", 0);
    line(os, "Food: " + foodText() + ", " + t + " person(s) x " + util::intToStr(days()) + " day(s)",
         foodCost());
    line(os, "Activities: " + util::intToStr(activities.size()) + " selected x " + t +
             " person(s)", activityCost());
    if (discount > 0) {
        os << "\n";
        line(os, "Subtotal", subtotal());
        line(os, "Agency discount (" + util::intToStr((int)(discount * 100 + 0.5)) + "%)",
             -discountAmount());
    }
    os << "\n";
    line(os, "TOTAL", total());
    return os.str();
}

double minimumEstimate(const Destination& d, const City& home, int travelers) {
    double km = d.roadKmFrom(home);
    vector<const Transport*> opts = buildTransportOptions(d, home, km);
    double cheapest = opts[0]->oneWayCost(travelers, km);
    for (size_t i = 1; i < opts.size(); ++i) {
        double cost = opts[i]->oneWayCost(travelers, km);
        if (cost < cheapest) cheapest = cost;
    }

    int nights = 0;                                   // at least the minimum stay
    if (d.suggestedNights(km) > 0) nights = 1;
    int rooms = (travelers + 1) / 2;
    // a day trip can be done with your own food; an overnight trip needs restaurant meals
    double food = 0;
    if (nights > 0) food = RESTAURANT_RATE * travelers * (nights + 1);
    return cheapest * 2
         + d.extraLegCost * travelers * 2
         + d.hotelPrice[0] * rooms * nights
         + food;
}

struct Booking {
    string id;
    string created;
    string name;
    string phone;
    string from;
    string destination;
    string travelDate;
    int    travelers = 1;
    int    nights = 0;
    string method;          // "Self-travel" or "Agency"
    string agency;
    double total = 0;
    string status;          // SELF-PLANNED / PENDING PAYMENT
    string officeVisit;     // date to pay at the office
};

// Saves bookings to a text file (one line each, '|' separated) and finds them again
// Two small helper functions used by BookingManager
vector<string> splitText(const string& s, char sep);   // "a|b|c" -> {"a", "b", "c"}
string cleanText(const string& s);                     // removes '|' from user text
string upper(string s);                                // "trv-1" -> "TRV-1"

class BookingManager {
public:
    BookingManager() {
        file_ = "bookings.txt";
    }

    string nextId(const string& prefix, int year) const;   // e.g. TRV-2026-0003
    bool   save(const Booking& b) const;
    bool   find(const string& id, Booking& out) const;
    bool   saveText(const string& filename, const string& text) const;

private:
    string file_;
};

vector<string> splitText(const string& s, char sep) {
    vector<string> parts;
    string cur;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == sep) { parts.push_back(cur); cur.clear(); }
        else cur += s[i];
    }
    parts.push_back(cur);
    return parts;
}

string cleanText(const string& s) {
    string out = s;
    for (size_t i = 0; i < out.size(); ++i)
        if (out[i] == '|') out[i] = '/';
    return out;
}

string BookingManager::nextId(const string& prefix, int year) const {
    string start = prefix + "-" + util::intToStr(year) + "-";
    int count = 0;
    ifstream in(file_.c_str());
    string lineText;
    while (getline(in, lineText))
        if (lineText.substr(0, start.size()) == start) ++count;
    ostringstream os;
    os << start << setw(4) << setfill('0') << (count + 1);
    return os.str();
}

bool BookingManager::save(const Booking& b) const {
    ofstream out(file_.c_str(), ios::app);
    if (!out) return false;
    out << b.id << '|' << b.created << '|' << cleanText(b.name) << '|' << cleanText(b.phone) << '|'
        << b.from << '|' << b.destination << '|' << b.travelDate << '|' << b.travelers << '|'
        << b.nights << '|' << b.method << '|' << b.agency << '|' << (long long)(b.total + 0.5) << '|'
        << b.status << '|' << b.officeVisit << "\n";
    return true;
}

string upper(string s) {
    for (size_t i = 0; i < s.size(); ++i) s[i] = (char)toupper(s[i]);
    return s;
}

bool BookingManager::find(const string& id, Booking& out) const {
    ifstream in(file_.c_str());
    string lineText;
    while (getline(in, lineText)) {
        vector<string> p = splitText(lineText, '|');
        if (p.size() < 14 || upper(p[0]) != upper(id)) continue;
        out.id = p[0];          out.created = p[1];   out.name = p[2];
        out.phone = p[3];       out.from = p[4];      out.destination = p[5];
        out.travelDate = p[6];
        out.travelers = atoi(p[7].c_str());
        out.nights = atoi(p[8].c_str());
        out.method = p[9];      out.agency = p[10];
        out.total = atof(p[11].c_str());
        out.status = p[12];     out.officeVisit = p[13];
        return true;
    }
    return false;
}

bool BookingManager::saveText(const string& filename, const string& text) const {
    ofstream out(filename.c_str());
    if (!out) return false;
    out << text;
    return true;
}

#endif

// UserInput.cpp - small helpers: safe input, money format, distance, dates
#ifndef USERINPUT_CPP
#define USERINPUT_CPP

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <ostream>
#include <sstream>
#include <string>

using namespace std;

// Simple calendar date (day, month, year)
struct Date {
    int d;
    int m;
    int y;
};

// Small helper functions used everywhere (input, printing, dates, maths)
namespace util {
    // ---- Safe console input (never crashes on letters / empty input) ----
    string readLine(const string& prompt, bool allowEmpty = false);
    int    readInt(const string& prompt, int lo, int hi);
    double readDouble(const string& prompt, double lo, double hi);
    bool   readYesNo(const string& prompt);

    // ---- Printing ----
    void   header(const string& title);
    void   section(const string& title);
    const int WIDTH = 106;                 // text wraps at this width
    const int RULE  = 90;                  // length of the separator lines
    void   rule(ostream& os, char c = '-', int n = RULE);
    int    centerPad(const string& text);  // spaces needed in front of text to centre it
    void   field(ostream& os, const string& label, const string& text, int labelWidth = 13);
    string money(double amount);           // 12345.6 -> "BDT 12,346"
    string hoursText(double hours);        // 2.5 -> "2 h 30 min"
    string intToStr(long long n);

    // ---- Maths ----
    double haversineKm(double lat1, double lon1, double lat2, double lon2);

    // ---- Dates ----
    Date   today();
    Date   addDays(Date date, int days);
    bool   isValid(Date date);
    int    daysBetween(Date from, Date to);
    int    dayOfWeek(Date date);           // 0 = Sunday ... 5 = Friday
    string toString(Date date);            // "20 Dec 2026 (Sun)"
    string monthName(int m);
    bool   monthInRange(int m, int from, int to);   // handles Nov-Feb wrap
}

namespace util {

string trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// ------------------------------------------------------------------ input

string readLine(const string& prompt, bool allowEmpty) {
    while (true) {
        cout << prompt;
        string s;
        if (!getline(cin, s)) {
            cout << "\n\nInput closed. Exiting program.\n";
            exit(0);
        }
        s = trim(s);
        if (!s.empty() || allowEmpty) return s;
        cout << "  [!] This field cannot be empty.\n";
    }
}

int readInt(const string& prompt, int lo, int hi) {
    while (true) {
        string s = readLine(prompt);
        stringstream ss(s);
        int value;
        char extra;
        if ((ss >> value) && !(ss >> extra) && value >= lo && value <= hi) return value;
        cout << "  [!] Please enter a whole number from " << lo << " to " << hi << ".\n";
    }
}

double readDouble(const string& prompt, double lo, double hi) {
    while (true) {
        string s = readLine(prompt);
        string clean;
        for (size_t i = 0; i < s.size(); ++i)
            if (s[i] != ',') clean += s[i];          // allow "15,000"
        stringstream ss(clean);
        double value;
        char extra;
        if ((ss >> value) && !(ss >> extra) && value >= lo && value <= hi) return value;
        cout << "  [!] Please enter a number from " << lo << " to " << hi << ".\n";
    }
}

bool readYesNo(const string& prompt) {
    while (true) {
        string s = readLine(prompt + " (y/n): ");
        char c = (char)tolower(s[0]);
        if (c == 'y') return true;
        if (c == 'n') return false;
        cout << "  [!] Please type y or n.\n";
    }
}

// --------------------------------------------------------------- printing

void rule(ostream& os, char c, int n) {
    os << string(n, c) << "\n";
}

// Number of spaces to print before the text so that it sits in the middle of the line
int centerPad(const string& text) {
    int pad = (RULE - (int)text.size()) / 2;
    if (pad < 0) pad = 0;
    return pad;
}

void header(const string& title) {
    cout << "\n\n";                        // small gap below the terminal's own command text
    rule(cout, '=');
    cout << string(centerPad(title), ' ') << title << "\n";
    rule(cout, '=');
}

void section(const string& title) {
    cout << "\n\n\n\n";                    // clear gap before each new step
    rule(cout, '-');
    cout << "  " << title << "\n";
    rule(cout, '-');
    cout << "\n";
}

// Prints "  Label        : text" and word-wraps long text under itself.
// An empty label continues the previous field (no colon).
void field(ostream& os, const string& label, const string& text, int labelWidth) {
    string indent(2 + labelWidth + 3, ' ');
    int width = WIDTH - (int)indent.size();
    if (label.empty()) os << indent;
    else               os << "  " << left << setw(labelWidth) << label << " : ";
    istringstream words(text);
    string w;
    int col = 0;
    while (words >> w) {
        if (col > 0 && col + 1 + (int)w.size() > width) {
            os << "\n" << indent;
            col = 0;
        } else if (col > 0) {
            os << ' ';
            ++col;
        }
        os << w;
        col += (int)w.size();
    }
    os << "\n";
}

string intToStr(long long n) {
    ostringstream os;
    os << n;
    return os.str();
}

string money(double amount) {
    bool negative = amount < 0;
    long long n = (long long)(fabs(amount) + 0.5);
    string digits = intToStr(n);
    string out;
    int count = 0;
    for (int i = (int)digits.size() - 1; i >= 0; --i) {
        out.insert(out.begin(), digits[i]);
        if (++count % 3 == 0 && i > 0) out.insert(out.begin(), ',');
    }
    string result = "BDT ";
    if (negative) result += "-";
    result += out;
    return result;
}

string hoursText(double hours) {
    int totalMin = (int)(hours * 60 + 0.5);
    if (totalMin < 60) return intToStr(totalMin) + " min";
    int h = totalMin / 60, m = totalMin % 60;
    // round to the nearest 10 minutes - these are estimates anyway
    m = (m + 5) / 10 * 10;
    if (m == 60) { ++h; m = 0; }
    string text = intToStr(h) + " h";
    if (m > 0) text += " " + intToStr(m) + " min";
    return text;
}

// ------------------------------------------------------------------ maths

double haversineKm(double lat1, double lon1, double lat2, double lon2) {
    const double R = 6371.0;                 // Earth radius in km
    const double PI = 3.14159265358979323846;
    double dLat = (lat2 - lat1) * PI / 180.0;
    double dLon = (lon2 - lon1) * PI / 180.0;
    double a = sin(dLat / 2) * sin(dLat / 2) +
               cos(lat1 * PI / 180.0) * cos(lat2 * PI / 180.0) *
               sin(dLon / 2) * sin(dLon / 2);
    return R * 2 * atan2(sqrt(a), sqrt(1 - a));
}

// ------------------------------------------------------------------ dates

tm toTm(Date date) {
    tm t = tm();
    t.tm_mday = date.d;
    t.tm_mon  = date.m - 1;
    t.tm_year = date.y - 1900;
    t.tm_hour = 12;                          // noon avoids DST edge cases
    mktime(&t);                              // normalises + fills tm_wday
    return t;
}

Date fromTm(const tm& t) {
    Date d = { t.tm_mday, t.tm_mon + 1, t.tm_year + 1900 };
    return d;
}

Date today() {
    time_t now = time(0);
    tm* t = localtime(&now);
    return fromTm(*t);
}

Date addDays(Date date, int days) {
    tm t = tm();
    t.tm_mday = date.d + days;
    t.tm_mon  = date.m - 1;
    t.tm_year = date.y - 1900;
    t.tm_hour = 12;
    mktime(&t);
    return fromTm(t);
}

bool isValid(Date date) {
    if (date.y < 2000 || date.y > 2100 || date.m < 1 || date.m > 12 || date.d < 1 || date.d > 31)
        return false;
    tm t = toTm(date);
    return t.tm_mday == date.d && t.tm_mon == date.m - 1;
}

int daysBetween(Date from, Date to) {
    tm a = toTm(from), b = toTm(to);
    double sec = difftime(mktime(&b), mktime(&a));
    return (int)floor(sec / 86400.0 + 0.5);
}

int dayOfWeek(Date date) {
    return toTm(date).tm_wday;
}

string monthName(int m) {
    const char* names[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (m < 1 || m > 12) return "?";
    return names[m - 1];
}

string toString(Date date) {
    const char* days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    ostringstream os;
    os << setfill('0') << setw(2) << date.d << "/" << setw(2) << date.m << "/" << date.y
       << " (" << days[dayOfWeek(date)] << ")";
    return os.str();
}

bool monthInRange(int m, int from, int to) {
    if (from <= to) return m >= from && m <= to;
    return m >= from || m <= to;             // e.g. Nov(11) .. Feb(2)
}

} // namespace util

#endif

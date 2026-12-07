// ============================================================
// SkyGuard - A Priority-Based Air Traffic Control Simulator
// Course: Computer Programming (1st Semester UG)
// Concepts: structures, arrays, pointers, loops, functions,
//           conditionals, file handling (bonus)
// Compile:  g++ -std=c++11 -Wall -o skyguard main.cpp
// Run:      ./skyguard        (Windows: skyguard.exe)
// ============================================================

#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace std;

// ---------- constants ----------
const int MAX_FLIGHTS  = 50;
const int MAX_RUNWAYS  = 3;
const int MAX_EVENTS   = 10;
const int LOW_FUEL     = 15;   // arrival with this much fuel (min) or less is "low fuel"
const int MAX_DEP_WAIT = 10;   // a departure waiting longer than this is moved up one level

const int ARRIVAL = 0, DEPARTURE = 1;
const int CLEAR = 0, RAIN = 1, FOG = 2, CROSSWIND = 3, STORM = 4;
const int FCFS = 0, PRIORITY = 1;

// ---------- structures ----------
struct Flight {
    char callsign[8];
    int  type;           // 0 arrival, 1 departure
    int  weightClass;    // 0 Light, 1 Medium, 2 Heavy
    int  requestTime;    // ETA (arrival) or ready time (departure)
    int  fuelMinutes;    // used only for arrivals
    bool emergency;
    bool boosted;        // departure moved up because it waited too long
    int  runway;         // assigned runway index, -1 if none
    int  scheduledTime;  // assigned slot
    int  status;         // 0 waiting, 1 scheduled, 2 diverted
};

struct Runway {
    int id;
    int operations;              // how many flights are scheduled here
    Flight* sched[MAX_FLIGHTS];  // pointers to those flights, sorted by time
};

struct WeatherEvent {
    int type;            // CLEAR..STORM
    int startTime;
    int endTime;         // event covers startTime <= t < endTime
    int closedRunway;    // used only for crosswind
};

struct Result {
    int totalDelay, longestWait, urgentDelay, scheduled;
    int holds, diversions, depDelayed, closureMinutes;
    int opsPerRunway[MAX_RUNWAYS];
    double avgDelay;
};

// ---------- global data (arrays) ----------
Flight       flights[MAX_FLIGHTS];
int          flightCount = 0;
Runway       runways[MAX_RUNWAYS];
int          numRunways = 2;
WeatherEvent events[MAX_EVENTS];
int          eventCount = 0;
Flight*      queueArr[MAX_FLIGHTS];   // array of POINTERS to flights

// minimum gap (minutes) between two operations on one runway: [first][second]
int separation[3][3] = { {1, 1, 1},
                         {2, 1, 1},
                         {3, 2, 2} };
// extra gap (minutes) added by each weather type
int weatherGap[5] = { 0, 1, 2, 0, 0 };

const char* classNames[3]   = { "Light", "Medium", "Heavy" };
const char* weatherNames[5] = { "Clear", "Rain", "Fog", "Crosswind", "Storm" };
// Input helpers
int readInt(const char* prompt, int lo, int hi) {
    int v;
    while (true) {
        cout << prompt;
        if (cin >> v && v >= lo && v <= hi) return v;
        if (cin.eof()) exit(0);
        cin.clear();
        cin.ignore(1000, '\n');
        cout << "Invalid input. Enter a number from "
             << lo << " to " << hi << ".\n";
    }
}

// Scenario and weather setup
void addFlight(const char* name, int type, int wc, int time,
               int fuel, bool emerg) {
    if (flightCount >= MAX_FLIGHTS) {
        cout << "Flight list is full.\n";
        return;
    }

    Flight* f = &flights[flightCount];

    strncpy(f->callsign, name, 7);
    f->callsign[7] = '\0';

    f->type = type;
    f->weightClass = wc;
    f->requestTime = time;
    f->fuelMinutes = fuel;
    f->emergency = emerg;
    f->boosted = false;
    f->runway = -1;
    f->scheduledTime = -1;
    f->status = 0;

    flightCount++;
}

void addWeather(int type, int start, int end, int runway) {
    if (eventCount >= MAX_EVENTS) {
        cout << "Weather list is full.\n";
        return;
    }

    events[eventCount].type = type;
    events[eventCount].startTime = start;
    events[eventCount].endTime = end;
    events[eventCount].closedRunway = runway;
    eventCount++;
}

void loadSample() {
    flightCount = 0;
    eventCount = 0;
    numRunways = 2;

    addFlight("PK887", ARRIVAL, 1, 1, 6, true);
    addFlight("QR904", ARRIVAL, 2, 1, 12, false);
    addFlight("DP101", DEPARTURE, 1, 0, 0, false);
    addFlight("DP202", DEPARTURE, 0, 1, 0, false);

    addWeather(RAIN, 0, 10, 0);

    cout << "Sample scenario loaded: 4 flights, 2 runways, rain T+0 to T+10.\n";
}

void addFlightManually() {
    char name[40];

    cout << "Callsign (no spaces, max 7 characters): ";
    cin >> name;

    int type =
        readInt("Type (0 = arrival, 1 = departure): ", 0, 1);

    int wc =
        readInt("Weight class (0 = Light, 1 = Medium, 2 = Heavy): ", 0, 2);

    int time =
        readInt("Request time in minutes (ETA or ready time, 0-120): ",
                0, 120);

    int fuel = 0;
    bool emerg = false;

    if (type == ARRIVAL) {
        fuel =
            readInt("Fuel remaining in minutes (1-300): ", 1, 300);

        emerg =
            (readInt("Emergency? (0 = no, 1 = yes): ", 0, 1) == 1);
    }

    addFlight(name, type, wc, time, fuel, emerg);
}
void generateRandom() {
    int seed = readInt("Seed number (same seed gives the same scenario): ", 1, 100000);
    int n = readInt("Number of flights (1-50): ", 1, MAX_FLIGHTS);
    srand(seed);
    flightCount = 0;
    for (int i = 0; i < n; i++) {
        char name[16];
        snprintf(name, sizeof(name), "FL%03d", i + 1);
        int type = rand() % 2;
        int wc = rand() % 3;
        int time = rand() % 30;
        int fuel = 5 + rand() % 55;
        bool emerg = (rand() % 15 == 0);
        if (type == DEPARTURE) { fuel = 0; emerg = false; }
        addFlight(name, type, wc, time, fuel, emerg);
    }
    cout << n << " random flights generated.\n";
}

void scenarioMenu() {
    cout << "\n1. Load sample scenario\n"
         << "2. Add a flight manually\n"
         << "3. Generate random scenario\n"
         << "4. Clear all flights\n";

    int c = readInt("Choice: ", 1, 4);

    switch (c) {
        case 1:
            loadSample();
            break;

        case 2:
            addFlightManually();
            break;

        case 3:
            generateRandom();
            break;

        case 4:
            flightCount = 0;
            cout << "Flights cleared.\n";
            break;
    }

    numRunways = readInt("Number of runways (2 or 3): ", 2, 3);
}
void weatherMenu() {
    cout << "\n1. Add a weather event\n"
         << "2. Clear all weather\n"
         << "3. Sample rain (T+0 to T+10)\n"
         << "4. Random weather\n";

    int c = readInt("Choice: ", 1, 4);

    switch (c) {
        case 1: {
            int type =
                readInt("Type (1 Rain, 2 Fog, 3 Crosswind, 4 Storm): ",
                        1, 4);

            int start =
                readInt("Start time (0-120): ", 0, 120);

            int end =
                readInt("End time (after start, up to 150): ",
                        start + 1, 150);

            int rw = 0;

            if (type == CROSSWIND)
                rw = readInt("Closed runway number: ",
                             1, numRunways) - 1;

            addWeather(type, start, end, rw);
            break;
        }

        case 2:
            eventCount = 0;
            cout << "Weather cleared.\n";
            break;

        case 3:
            eventCount = 0;
            addWeather(RAIN, 0, 10, 0);
            break;

        case 4: {
            int seed = readInt("Seed number: ", 1, 100000);

            srand(seed);
            eventCount = 0;

            for (int k = 0; k < 3; k++) {
                int type = 1 + rand() % 4;

                int start = rand() % 25;
                                int len = 3 + rand() % 8;

                addWeather(type,
                           start,
                           start + len,
                           rand() % numRunways);
            }

            cout << "3 random weather events created.\n";
            break;
        }
    }
}


// ============================================================
// Weather logic
// ============================================================
int getExtraGap(int time) {
    int extra = 0;
    for (int i = 0; i < eventCount; i++) {
        WeatherEvent* e = events + i;
        if (time >= e->startTime && time < e->endTime && weatherGap[e->type] > extra)
            extra = weatherGap[e->type];
    }
    return extra;
}

// true if the runway is closed at 'time'; *openAt receives the time it reopens
bool isRunwayClosed(int runwayId, int time, int* openAt) {
    for (int i = 0; i < eventCount; i++) {
        WeatherEvent* e = events + i;
        bool inWindow = (time >= e->startTime && time < e->endTime);
        bool affects = (e->type == STORM) || (e->type == CROSSWIND && e->closedRunway == runwayId);
        if (inWindow && affects) {
            *openAt = e->endTime;
            return true;
        }
    }
    return false;
}


// ============================================================
// Display
// ============================================================
void showScenario() {
    cout << "\nRunways: " << numRunways << "\n\n";
    cout << left << setw(10) << "CALLSIGN" << setw(6) << "TYPE" << setw(8) << "CLASS"
         << setw(10) << "REQ TIME" << setw(11) << "FUEL(min)" << "EMERGENCY\n";
    for (int i = 0; i < flightCount; i++) {
        Flight* f = flights + i;
        cout << left << setw(10) << f->callsign
             << setw(6) << (f->type == ARRIVAL ? "ARR" : "DEP")
             << setw(8) << classNames[f->weightClass]
             << "T+" << setw(8) << f->requestTime;
        if (f->type == ARRIVAL) cout << setw(11) << f->fuelMinutes << (f->emergency ? "YES" : "No");
        else cout << setw(11) << "-" << "No";
        cout << "\n";
    }
    if (flightCount == 0) cout << "(no flights yet)\n";

    cout << "\nWEATHER:";
    if (eventCount == 0) cout << " Clear (no events)";
    cout << "\n";
    for (int i = 0; i < eventCount; i++) {
        WeatherEvent* e = events + i;
        cout << "  " << weatherNames[e->type] << " T+" << e->startTime << " to T+" << e->endTime;
        if (e->type == RAIN || e->type == FOG) cout << " (+" << weatherGap[e->type] << " min added to every gap)";
        else if (e->type == CROSSWIND) cout << " (runway R" << e->closedRunway + 1 << " closed)";
        else cout << " (all runways closed)";
        cout << "\n";
    }

    cout << "\nSeparation (minutes between operations on one runway)\n";
    cout << left << setw(14) << "Second:" << setw(8) << "Light" << setw(8) << "Medium" << "Heavy\n";
    for (int a = 0; a < 3; a++) {
        cout << "First " << left << setw(8) << classNames[a];
        for (int b = 0; b < 3; b++) cout << setw(8) << separation[a][b];
        cout << "\n";
    }
}

// ============================================================
// Scheduling logic
// ============================================================
int priorityClass(Flight* f) {
    if (f->emergency) return 0;
    if (f->type == ARRIVAL) return (f->fuelMinutes <= LOW_FUEL) ? 1 : 2;
    return f->boosted ? 2 : 3;
}

// true if flight a must come before flight b
bool comesBefore(Flight* a, Flight* b, int strategy) {
    if (strategy == PRIORITY) {
        int ca = priorityClass(a), cb = priorityClass(b);
        if (ca != cb) return ca < cb;
    }
    return a->requestTime < b->requestTime;
}

void sortQueue(int strategy) {
    // insertion sort on the array of pointers (stable)
    for (int i = 1; i < flightCount; i++) {
        Flight* key = *(queueArr + i);
        int j = i - 1;
        while (j >= 0 && comesBefore(key, *(queueArr + j), strategy)) {
            *(queueArr + j + 1) = *(queueArr + j);
            j--;
        }
        *(queueArr + j + 1) = key;
    }
}

// Finds the earliest safe time for flight f on runway r. The flight may use a gap
// BETWEEN flights already scheduled, as long as spacing is kept on both sides.
int earliestSlot(Flight* f, Runway* r, bool useWeather, int* position) {
    int n = r->operations;
    for (int p = 0; p <= n; p++) {                  // try the gap before operation p
        int slot = f->requestTime;
        if (p > 0) {
            Flight* prev = r->sched[p - 1];
            int gap = separation[prev->weightClass][f->weightClass];
            if (useWeather) gap += getExtraGap(prev->scheduledTime);
            if (prev->scheduledTime + gap > slot) slot = prev->scheduledTime + gap;
        }
        if (useWeather) {
            int openAt;
            while (isRunwayClosed(r->id, slot, &openAt)) slot = openAt;
        }
        if (p == n) { *position = p; return slot; }   // after the last flight
        Flight* next = r->sched[p];
        int need = separation[f->weightClass][next->weightClass];
        if (useWeather) need += getExtraGap(slot);
        if (slot + need <= next->scheduledTime) { *position = p; return slot; }
    }
    *position = n;
    return 0;                                        // not reached
}

Runway* pickRunway(Flight* f, bool useWeather, int* slotOut, int* posOut) {
    Runway* best = &runways[0];
    int bestPos;
    int bestSlot = earliestSlot(f, best, useWeather, &bestPos);
    for (int i = 1; i < numRunways; i++) {
        int pos;
        int s = earliestSlot(f, &runways[i], useWeather, &pos);
        if (s < bestSlot) {
            bestSlot = s;
            bestPos = pos;
            best = &runways[i];
        }
    }
    *slotOut = bestSlot;
    *posOut = bestPos;
    return best;
}

void scheduleAll(int strategy, bool useWeather) {
    for (int i = 0; i < flightCount; i++) {
        flights[i].runway = -1;
        flights[i].scheduledTime = -1;
        flights[i].status = 0;
        queueArr[i] = &flights[i];
    }
    for (int r = 0; r < numRunways; r++) {
        runways[r].id = r;
        runways[r].operations = 0;
    }
    sortQueue(strategy);

    for (int i = 0; i < flightCount; i++) {
        Flight* f = *(queueArr + i);
        int slot, pos;
        Runway* best = pickRunway(f, useWeather, &slot, &pos);
        if (f->type == ARRIVAL && slot - f->requestTime > f->fuelMinutes) {
            f->status = 2;               // would run out of fuel: divert
            continue;
        }
        f->runway = best->id;
        f->scheduledTime = slot;
        f->status = 1;
        for (int k = best->operations; k > pos; k--)   // make room, keep list sorted
            best->sched[k] = best->sched[k - 1];
        best->sched[pos] = f;
        best->operations++;
    }
}

// ============================================================
// Conflict check (independent re-check of the finished schedule)
// ============================================================
int detectConflicts(bool useWeather) {
    int count = 0;
    for (int r = 0; r < numRunways; r++) {
        Flight* list[MAX_FLIGHTS];
        int n = 0;
        for (int i = 0; i < flightCount; i++)
            if (flights[i].status == 1 && flights[i].runway == r) list[n++] = &flights[i];
        for (int i = 1; i < n; i++) {            // sort by scheduled time
            Flight* key = list[i];
            int j = i - 1;
            while (j >= 0 && list[j]->scheduledTime > key->scheduledTime) {
                list[j + 1] = list[j];
                j--;
            }
            list[j + 1] = key;
        }
        for (int i = 0; i < n; i++) {
            int openAt;
            if (useWeather && isRunwayClosed(r, list[i]->scheduledTime, &openAt)) {
                cout << "  CONFLICT: " << list[i]->callsign << " uses R" << r + 1
                     << " while it is closed.\n";
                count++;
            }
            if (i > 0) {
                Flight* a = list[i - 1];
                Flight* b = list[i];
                int need = separation[a->weightClass][b->weightClass];
                if (useWeather) need += getExtraGap(a->scheduledTime);
                if (b->scheduledTime - a->scheduledTime < need) {
                    cout << "  CONFLICT: " << a->callsign << " and " << b->callsign << " on R"
                         << r + 1 << " are " << b->scheduledTime - a->scheduledTime
                         << " min apart (need " << need << ").\n";
                    count++;
                }
            }
        }
    }
    return count;
}

void computeResult(Result* res) {
    Result zero = {};
    *res = zero;
    for (int i = 0; i < flightCount; i++) {
        Flight* f = flights + i;
        if (f->status == 2) { res->diversions++; continue; }
        int delay = f->scheduledTime - f->requestTime;
        res->totalDelay += delay;
        res->scheduled++;
        if (delay > res->longestWait) res->longestWait = delay;
        if (f->type == ARRIVAL && delay > 0) res->holds++;
        if (f->type == DEPARTURE && delay > 0) res->depDelayed++;
        if (f->emergency || (f->type == ARRIVAL && f->fuelMinutes <= LOW_FUEL))
            res->urgentDelay += delay;
        res->opsPerRunway[f->runway]++;
    }
    res->avgDelay = res->scheduled > 0 ? (double)res->totalDelay / res->scheduled : 0.0;
    for (int i = 0; i < eventCount; i++)
        if (events[i].type == CROSSWIND || events[i].type == STORM)
            res->closureMinutes += events[i].endTime - events[i].startTime;
}

void runStrategy(int strategy, bool useWeather, Result* res) {
    for (int i = 0; i < flightCount; i++) flights[i].boosted = false;
    while (true) {
        scheduleAll(strategy, useWeather);
        if (strategy != PRIORITY) break;
        bool changed = false;               // aging rule for long-waiting departures
        for (int i = 0; i < flightCount; i++) {
            Flight* f = flights + i;
            if (f->type == DEPARTURE && f->status == 1 && !f->boosted &&
                f->scheduledTime - f->requestTime > MAX_DEP_WAIT) {
                f->boosted = true;
                changed = true;
            }
        }
        if (!changed) break;
    }
    computeResult(res);
}

// ============================================================
// Reports
// ============================================================
void printSchedule(const char* title) {
    cout << "\n" << title << "\n";
    cout << left << setw(7) << "ORDER" << setw(8) << "FLIGHT" << setw(6) << "TYPE"
         << setw(5) << "RWY" << setw(7) << "TIME" << setw(7) << "DELAY" << "NOTE\n";
    for (int i = 0; i < flightCount; i++) {
        Flight* f = *(queueArr + i);
        cout << left << setw(7) << i + 1 << setw(8) << f->callsign
             << setw(6) << (f->type == ARRIVAL ? "ARR" : "DEP");
        if (f->status == 1) {
            cout << "R" << setw(4) << f->runway + 1
                 << "T+" << setw(5) << f->scheduledTime
                 << setw(7) << f->scheduledTime - f->requestTime;
        } else {
            cout << setw(5) << "-" << setw(7) << "-" << setw(7) << "-";
        }
        if (f->status == 2) cout << "DIVERT (fuel)";
        else if (f->emergency) cout << "EMERGENCY";
        else if (f->type == ARRIVAL && f->fuelMinutes <= LOW_FUEL) cout << "LOW FUEL";
        else if (f->boosted) cout << "AGED";
        cout << "\n";
    }
}

void printSummary(Result* res, bool useWeather) {
    cout << "\nConflict check:\n";
    int c = detectConflicts(useWeather);
    cout << "  " << c << " unsafe pairs found.\n";
    cout << "Arrival holds: " << res->holds << "   Diversions: " << res->diversions
         << "   Runway closures: " << res->closureMinutes << " min\n";
    cout << "Total delay: " << res->totalDelay << " min   Average: " << fixed
         << setprecision(2) << res->avgDelay << " min   Longest wait: " << res->longestWait << " min\n";
    cout << "Runway use: ";
    for (int r = 0; r < numRunways; r++) {
        cout << "R" << r + 1 << " " << res->opsPerRunway[r] << " operations";
        if (r < numRunways - 1) cout << " | ";
    }
    cout << "\n";
}

void logResult(const char* name, Result* res) {
    ofstream log("skyguard_log.txt", ios::app);
    if (!log.is_open()) return;
    log << name << ": flights=" << flightCount << " runways=" << numRunways
        << " totalDelay=" << res->totalDelay << " longest=" << res->longestWait
        << " holds=" << res->holds << " diversions=" << res->diversions << "\n";
}

void runOne(int strategy) {
    if (flightCount == 0) { cout << "Load a scenario first (option 1).\n"; return; }
    Result res;
    runStrategy(strategy, true, &res);
    char title[80];
    snprintf(title, sizeof(title), "%s SCHEDULE (%d runways)",
             strategy == FCFS ? "FCFS" : "PRIORITY", numRunways);
    printSchedule(title);
    printSummary(&res, true);
    logResult(strategy == FCFS ? "FCFS" : "PRIORITY", &res);
}

void compareStrategies() {
    if (flightCount == 0) { cout << "Load a scenario first (option 1).\n"; return; }
    Result a, b;
    runStrategy(FCFS, true, &a);
    runStrategy(PRIORITY, true, &b);
    cout << "\n" << left << setw(38) << "" << setw(10) << "FCFS" << "PRIORITY\n";
    cout << left << setw(38) << "Total delay (min)" << setw(10) << a.totalDelay << b.totalDelay << "\n";
    cout << left << setw(38) << "Average delay (min)" << fixed << setprecision(2)
         << setw(10) << a.avgDelay << b.avgDelay << "\n";
    cout << left << setw(38) << "Longest wait (min)" << setw(10) << a.longestWait << b.longestWait << "\n";
    cout << left << setw(38) << "Delay of emergency/low-fuel flights" << setw(10) << a.urgentDelay << b.urgentDelay << "\n";
    cout << left << setw(38) << "Diversions" << setw(10) << a.diversions << b.diversions << "\n";
    int diff = b.totalDelay - a.totalDelay;
    cout << "\nResult: priority changes total delay by " << (diff >= 0 ? "+" : "") << diff
         << " min and urgent-flight delay from " << a.urgentDelay << " to " << b.urgentDelay << " min.\n";
    logResult("COMPARE-FCFS", &a);
    logResult("COMPARE-PRIORITY", &b);
}

void compareWeather() {
    if (flightCount == 0) { cout << "Load a scenario first (option 1).\n"; return; }
    Result clear, wet;
    runStrategy(PRIORITY, false, &clear);
    runStrategy(PRIORITY, true, &wet);
    cout << "\n" << left << setw(24) << "Priority strategy" << setw(8) << "CLEAR" << "WEATHER\n";
    cout << left << setw(24) << "Total delay (min)" << setw(8) << clear.totalDelay << wet.totalDelay << "\n";
    cout << left << setw(24) << "Diversions" << setw(8) << clear.diversions << wet.diversions << "\n";
    int diff = wet.totalDelay - clear.totalDelay;
    cout << "\nWeather impact: " << (diff >= 0 ? "+" : "") << diff << " minutes of total delay.\n";
}


// ============================================================
// File handling (bonus)
// ============================================================
void saveSession() {
    char name[60];
    cout << "File name to save (for example session1.txt): ";
    cin >> name;
    ofstream out(name);
    if (!out.is_open()) { cout << "Could not open file for writing.\n"; return; }
    out << "SKYGUARD 1\n" << numRunways << "\n" << flightCount << "\n";
    for (int i = 0; i < flightCount; i++) {
        Flight* f = flights + i;
        out << f->callsign << " " << f->type << " " << f->weightClass << " " << f->requestTime
            << " " << f->fuelMinutes << " " << (f->emergency ? 1 : 0) << "\n";
    }
    out << eventCount << "\n";
    for (int i = 0; i < eventCount; i++)
        out << events[i].type << " " << events[i].startTime << " " << events[i].endTime
            << " " << events[i].closedRunway << "\n";
    cout << "Session saved to " << name << ".\n";
}

void loadSession() {
    char name[60];
    cout << "File name to load: ";
    cin >> name;
    ifstream in(name);
    if (!in.is_open()) { cout << "File not found.\n"; return; }
    char header[20];
    int version, nr, nf, ne;
    if (!(in >> header >> version >> nr >> nf) || strcmp(header, "SKYGUARD") != 0 ||
        nr < 2 || nr > MAX_RUNWAYS || nf < 0 || nf > MAX_FLIGHTS) {
        cout << "This is not a valid SkyGuard file.\n";
        return;
    }
    flightCount = 0;
    eventCount = 0;
    numRunways = nr;
    for (int i = 0; i < nf; i++) {
        char cs[20];
        int type, wc, time, fuel, em;
        if (!(in >> cs >> type >> wc >> time >> fuel >> em)) { cout << "File is damaged.\n"; return; }
        addFlight(cs, type, wc, time, fuel, em == 1);
    }
    if (in >> ne) {
        for (int i = 0; i < ne && i < MAX_EVENTS; i++) {
            int t, s, e, rw;
            if (in >> t >> s >> e >> rw) addWeather(t, s, e, rw);
        }
    }
    cout << "Loaded " << flightCount << " flights and " << eventCount << " weather events.\n";
}
// ============================================================
// Main menu
// ============================================================
int main() {
    int choice;
    do {
        cout << "\n==========================================\n"
             << "   SKYGUARD - Priority-Based ATC Simulator\n"
             << "==========================================\n"
             << " 1. Load or generate flight scenario\n"
             << " 2. Set weather events\n"
             << " 3. Show scenario and weather\n"
             << " 4. Run first-come-first-served (FCFS)\n"
             << " 5. Run priority strategy\n"
             << " 6. Compare FCFS and priority\n"
             << " 7. Compare with and without weather\n"
             << " 8. Save session to file\n"
             << " 9. Load session from file\n"
             << " 0. Exit\n";
        choice = readInt("Enter choice: ", 0, 9);
        switch (choice) {
            case 1: scenarioMenu(); break;
            case 2: weatherMenu(); break;
            case 3: showScenario(); break;
            case 4: runOne(FCFS); break;
            case 5: runOne(PRIORITY); break;
            case 6: compareStrategies(); break;
            case 7: compareWeather(); break;
            case 8: saveSession(); break;
            case 9: loadSession(); break;
            case 0: cout << "Goodbye.\n"; break;
        }
    } while (choice != 0);
    return 0;
}

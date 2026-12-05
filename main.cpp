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

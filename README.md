# SkyGuard: A Priority-Based Air Traffic Control Simulator

Course: Computer Programming (1st Semester UG)

## Group members
| Name | Registration no. | GitHub username |
| --- | --- | --- |
| Zainab Fatima (leader) | 09-131262-092 | Zainabfatima992 |
| Saffa Sikandar | 09-131262-102 | sikandarsaffa-a11y |

## What it does
A C++ console simulator for a small airport with 2 or 3 runways. It schedules arriving and
departing flights on runways using aircraft-size spacing, emergency and low-fuel priority,
weather effects (rain, fog, crosswind, storm) and fuel-based diversion. It compares
first-come-first-served with a priority strategy and reports delay, conflicts and statistics.
Scenarios can be saved to and loaded from text files.

## How to run
```
g++ -std=c++11 -Wall -o skyguard main.cpp
./skyguard          # on Windows PowerShell: .\skyguard
```
Quick start: choose option 1 then 1 (sample scenario), enter 2 runways, then run options 4, 5, 6 and 7.

## Note
Separation times and weather effects are simplified teaching values, not real aviation rules.
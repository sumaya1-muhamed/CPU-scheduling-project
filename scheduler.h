#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <vector>
#include "Process.h"

const int FCFS = 1, SJF = 2, SRTF = 3, PRIORITY = 4, RR = 5;


std::vector<int> simulate(std::vector<Process>& p, int type, int quantum);

#endif
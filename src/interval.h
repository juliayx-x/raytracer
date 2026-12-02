#ifndef INTERVAL_H
#define INTERVAL_H

class interval {
public:
    double min, max;
    interval() : min(+infinity), max(-infinity) {}
    interval(double min, double max) : min(min), max(max) {}
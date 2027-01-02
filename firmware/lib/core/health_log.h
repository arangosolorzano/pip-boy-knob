#pragma once
#include <map>
#include <string>

// Daily log of drinks and steps, hardware independent. Days are consecutive numbers in local time.
enum HealthItem { HEALTH_WATER, HEALTH_COFFEE, HEALTH_BEER, HEALTH_STEPS, HEALTH_ITEMS };

int day_number(int year, int month, int day);  // 0 = 1970-01-01
void civil_date(int day, int& year, int& month, int& date);
int weekday(int day);                          // 0 = Sunday

class HealthLog {
public:
    static constexpr int kMaxDays = 100;  // the oldest ones are dropped

    int get(int day, HealthItem item) const;
    void set(int day, HealthItem item, int value);     // drinks: 0..99; steps: 0..999999
    int add(int day, HealthItem item, int delta);      // returns the new value
    int week_total(int last_day, HealthItem item) const;  // the 7 days ending on last_day

    // For the phone: "day,water,coffee,beer,steps" of the 7 days ending on last_day, oldest first, separated by ";".
    std::string week_text(int last_day) const;

    // One line per day: YYYY-MM-DD,water,coffee,beer,steps. Malformed lines are ignored.
    std::string serialize() const;
    void parse(const std::string& text);

private:
    struct Counts {
        int v[HEALTH_ITEMS] = {};
    };
    std::map<int, Counts> days_;
};

#pragma once
#include <stddef.h>

#include <string>
#include <vector>

// Daily steps from the Google Health API: https://developers.google.com/health/aggregate-data
constexpr const char* kStepsTokenUrl = "https://oauth2.googleapis.com/token";
constexpr const char* kStepsUrl = "https://health.googleapis.com/v4/users/me/dataTypes/steps/dataPoints:dailyRollUp";

// The owner's own Google Cloud client and the permission it got. pc/google_steps.py sends them over the USB cable.
struct StepsAccount {
    std::string client_id, client_secret, refresh_token;
    bool valid() const { return !client_id.empty() && !client_secret.empty() && !refresh_token.empty(); }
};
StepsAccount steps_account(const std::string& text);  // CLIENT_ID=, CLIENT_SECRET= and REFRESH_TOKEN= lines

struct StepsToken {  // opens the API for about an hour
    std::string access;
    int seconds = 0;
};
std::string steps_token_form(const StepsAccount& account);
bool steps_token(char* json, size_t len, StepsToken& token);  // modifies json

struct DaySteps {
    int day;  // as in health_log.h
    int steps;
};
std::string steps_request(int today, int days);
std::vector<DaySteps> steps_parse(char* json, size_t len);  // modifies json; days without a figure are left out

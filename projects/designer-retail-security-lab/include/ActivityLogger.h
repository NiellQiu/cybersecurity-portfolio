#ifndef ACTIVITYLOGGER_H
#define ACTIVITYLOGGER_H

#include "Database.h"
#include "User.h"
#include <string>

/**
 * Centralized Activity Logging for Database
 * Logs all user activities to activity_logs table
 */
class ActivityLogger {
public:
    /**
     * Log user activity to database
     * @param user Current logged-in user
     * @param activityType Type of activity (LOGIN, LOGOUT, CREATE_SALE, etc.)
     * @param description Detailed description of the activity
     * @param ipAddress Optional IP address (default: "127.0.0.1")
     * @return true if logged successfully, false otherwise
     */
    static bool log(User* user, const std::string& activityType, 
                    const std::string& description, 
                    const std::string& ipAddress = "127.0.0.1");
    
    /**
     * Log activity by user ID (when User object not available)
     */
    static bool logByUserId(int userId, const std::string& activityType,
                           const std::string& description,
                           const std::string& ipAddress = "127.0.0.1");
};

#endif // ACTIVITYLOGGER_H

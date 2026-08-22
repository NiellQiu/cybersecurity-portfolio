#include "ActivityLogger.h"
#include "Utils.h"
#include <iostream>

bool ActivityLogger::log(User* user, const std::string& activityType,
                        const std::string& description,
                        const std::string& ipAddress) {
    if (!user) {
        UI::printError("No user provided for activity logging");
        return false;
    }
    
    return logByUserId(user->getUserId(), activityType, description, ipAddress);
}

bool ActivityLogger::logByUserId(int userId, const std::string& activityType,
                                 const std::string& description,
                                 const std::string& ipAddress) {
    try {
        Database* db = Database::getInstance();
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected for activity logging");
            return false;
        }
        
        std::string query = "INSERT INTO activity_logs (user_id, activity_type, description, ip_address) "
                          "VALUES (?, ?, ?, ?)";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare activity log statement");
            return false;
        }
        
        pstmt->setInt(1, userId);
        pstmt->setString(2, activityType);
        pstmt->setString(3, description);
        pstmt->setString(4, ipAddress);
        
        pstmt->executeUpdate();
        return true;
        
    } catch (sql::SQLException& e) {
        UI::printError("Error logging activity to database: " + std::string(e.what()));
        return false;
    } catch (...) {
        UI::printError("Unknown error logging activity");
        return false;
    }
}

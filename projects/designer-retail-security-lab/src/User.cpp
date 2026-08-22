#include "User.h"
#include <iostream>
#include <stdexcept>

User::User() : userId(0), role(UserRole::SALES_ASSOCIATE), isActive(true),
               lastLogin(0), lastActivity(0) {
}

User::User(int id, const std::string& uname, const std::string& email,
           const std::string& fname, UserRole r)
    : userId(id), username(uname), email(email), fullName(fname), role(r),
      isActive(true), lastLogin(0), lastActivity(0) {
}

std::string User::getRoleString() const {
    try {
        switch (role) {
            case UserRole::SUPERADMIN:
                return "Superadmin";
            case UserRole::ADMIN:
                return "Admin";
            case UserRole::SALES_ASSOCIATE:
                return "Sales Associate";
            case UserRole::STORE_MANAGER:
                return "Store Manager";
            default:
                return "Unknown";
        }
    } catch (...) {
        return "Unknown";
    }
}

UserRole User::stringToRole(const std::string& roleStr) {
    try {
        if (roleStr == "Superadmin") return UserRole::SUPERADMIN;
        if (roleStr == "Admin") return UserRole::ADMIN;
        if (roleStr == "Sales Associate") return UserRole::SALES_ASSOCIATE;
        if (roleStr == "Store Manager") return UserRole::STORE_MANAGER;
    } catch (...) {
        std::cerr << "Error converting string to role" << std::endl;
    }
    
    return UserRole::SALES_ASSOCIATE; // Default safe role
}

void User::setRole(UserRole role) {
    this->role = role;
}

void User::setRole(const std::string& roleStr) {
    this->role = stringToRole(roleStr);
}

std::string User::getRole() const {
    return getRoleString();
}

bool User::hasPermission(const std::string& action) const {
    try {
        // Superadmin has all permissions
        if (role == UserRole::SUPERADMIN) {
            return true;
        }
        
        // Admin permissions
        if (role == UserRole::ADMIN) {
            if (action == "manage_users" || action == "view_reports" ||
                action == "manage_inventory" || action == "manage_sales" ||
                action == "view_all_data") {
                return true;
            }
        }
        
        // Store Manager permissions
        if (role == UserRole::STORE_MANAGER) {
            if (action == "view_reports" || action == "manage_inventory" ||
                action == "view_sales" || action == "manage_stock") {
                return true;
            }
        }
        
        // Sales Associate permissions
        if (role == UserRole::SALES_ASSOCIATE) {
            if (action == "process_sales" || action == "view_products") {
                return true;
            }
        }
        
        return false;
    } catch (...) {
        std::cerr << "Error checking permission" << std::endl;
        return false;
    }
}

void User::updateActivity() {
    try {
        lastActivity = std::time(nullptr);
    } catch (...) {
        std::cerr << "Error updating activity timestamp" << std::endl;
    }
}

bool User::isSessionExpired(int timeoutSeconds) const {
    try {
        if (lastActivity == 0) {
            return true; // No activity recorded
        }
        
        std::time_t now = std::time(nullptr);
        double diff = std::difftime(now, lastActivity);
        
        return diff > timeoutSeconds;
    } catch (...) {
        std::cerr << "Error checking session expiration" << std::endl;
        return true; // Safer to expire on error
    }
}

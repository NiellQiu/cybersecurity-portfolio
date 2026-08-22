#ifndef AUTHMANAGER_H
#define AUTHMANAGER_H

#include "Database.h"
#include "User.h"
#include <string>
#include <memory>
#include <ctime>

// Handles login, logout, password hashing, session stuff
// Uses SHA-256 for passwords, locks accounts after too many failed attempts
class AuthManager {
private:
    Database* db;
    std::unique_ptr<User> currentUser;
    std::time_t lastActivityTime;
    
    // Check if account got locked from too many failed logins
    bool isAccountLocked(const std::string& username);
    
    // Log the login attempt (success or failure)
    void logLoginAttempt(const std::string& username, bool success);
    
public:
    AuthManager();
    ~AuthManager();
    
    // Login - username and password are case-sensitive
    // Credentials must be provisioned separately for the local lab
    bool login(const std::string& username, const std::string& password);
    
    // Logout and clear session
    void logout();
    
    // Get the currently logged in user (nullptr if not logged in)
    User* getCurrentUser();
    
    // Check if someone is logged in
    bool isLoggedIn() const;
    
    // Hash password with SHA-256 (static so UserManager can use it too)
    // Returns 64-char hex string
    static std::string hashPassword(const std::string& password);
    
    // Check if password matches the hash
    static bool verifyPassword(const std::string& password, const std::string& hash);
    
    // Make sure password meets requirements (8+ chars, uppercase, lowercase, number, special)
    static bool validatePasswordStrength(const std::string& password);
    
    // Update activity timestamp
    void updateActivity();
    
    // Update when user last did something (for session timeout)
    void updateLastActivity();
    
    // Check if session expired (default 2 minutes)
    bool checkSessionTimeout();
    
    // User changes their own password
    bool changePassword(const std::string& oldPassword, const std::string& newPassword);
    
    // Admin resets someone else's password
    bool resetPassword(const std::string& username, const std::string& newPassword);
};

#endif // AUTHMANAGER_H

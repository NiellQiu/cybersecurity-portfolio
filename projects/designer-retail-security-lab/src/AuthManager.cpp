#include "AuthManager.h"
#include "ActivityLogger.h"
#include "Utils.h"
#include "Config.h"
#include <openssl/sha.h>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <ctime>

AuthManager::AuthManager() : db(nullptr), currentUser(nullptr), lastActivityTime(0) {
    try {
        db = Database::getInstance();
        if (!db) {
            UI::printError("Failed to get database instance");
        }
        updateLastActivity();
    } catch (const std::exception& e) {
        std::cerr << "Error initializing AuthManager: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error initializing AuthManager" << std::endl;
    }
}

AuthManager::~AuthManager() {
    try {
        logout();
    } catch (...) {
        // Don't throw in destructor
    }
}

bool AuthManager::login(const std::string& username, const std::string& password) {
    try {
        // Make sure they actually entered something
        if (username.empty() || password.empty()) {
            UI::printError("Username and password cannot be empty");
            return false;
        }
        
        if (!Utils::isValidUsername(username)) {
            UI::printError("Invalid username format");
            logLoginAttempt(username, false);
            return false;
        }
        
        // Check if account is locked
        if (isAccountLocked(username)) {
            std::cout << "\n";
            UI::printError("ACCOUNT LOCKED");
            UI::printWarning("Your account is temporarily locked due to multiple failed");
            UI::printWarning("login attempts. Please try again later or contact admin.");
            UI::printTip("Admin can unlock account from User Management menu");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Use prepared statement to avoid SQL injection
        // BINARY makes username comparison case-sensitive
        std::string query = "SELECT user_id, username, password_hash, email, full_name, "
                          "role, is_active, two_factor_enabled, two_factor_secret "
                          "FROM users WHERE BINARY username = ? AND is_active = TRUE";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare login statement");
            return false;
        }
        
        pstmt->setString(1, username);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res || !res->next()) {
            std::cout << "\n";
            UI::printError("LOGIN FAILED");
            UI::printWarning("Invalid username or password");
            std::cout << "\n";
            UI::printTip("Username is case-sensitive! Check exact spelling.");
            UI::printTip("Use the credentials provisioned for your local lab.");
            UI::printTip("Contact the local administrator if access is required.");
            logLoginAttempt(username, false);
            return false;
        }
        
        // Retrieve stored password hash from database
        std::string storedHash = res->getString("password_hash");
        
        // Hash the provided password for comparison
        std::string inputHash = hashPassword(password);
        
        // Verify password hash matches
        if (inputHash != storedHash) {
            std::cout << "\n";
            UI::printError("LOGIN FAILED - INCORRECT PASSWORD");
            UI::printWarning("The password you entered is incorrect.");
            std::cout << "\n";
            UI::printInfo("Remember:");
            UI::printTip("Passwords are case-sensitive.");
            UI::printTip("Use the credentials provisioned for your local lab.");
            std::cout << "\n";
            UI::printInfo("Troubleshooting:");
            UI::printTip("Contact admin to reset your password");
            
            logLoginAttempt(username, false);
            return false;
        }
        
        // Login worked, create user object
        currentUser.reset(new User());
        if (!currentUser) {
            UI::printError("Failed to allocate memory for user");
            return false;
        }
        
        currentUser->setUserId(res->getInt("user_id"));
        currentUser->setUsername(res->getString("username"));
        currentUser->setPasswordHash(storedHash);
        currentUser->setEmail(res->getString("email"));
        currentUser->setFullName(res->getString("full_name"));
        
        // Convert role string from DB to enum
        std::string roleStr = res->getString("role");
        currentUser->setRole(roleStr);
        
        // Update last activity
        updateLastActivity();
        
        // Log successful login
        logLoginAttempt(username, true);
        
        // Log to activity_logs table
        ActivityLogger::log(currentUser.get(), "LOGIN", 
                           "User " + username + " logged in successfully");
        
        // Reset failed login attempts
        std::string resetQuery = "UPDATE users SET failed_login_attempts = 0, "
                               "account_locked_until = NULL WHERE username = ?";
        auto resetStmt = db->prepareStatement(resetQuery);
        if (resetStmt) {
            resetStmt->setString(1, username);
            resetStmt->executeUpdate();
        }
        
        // Success message
        std::cout << "\n";
        UI::printSuccess("LOGIN SUCCESSFUL");
        UI::printCentered("Welcome, " + currentUser->getFullName() + "!", UI::COLOR_BRIGHT_GREEN + UI::COLOR_BOLD);
        UI::printCentered("Email: " + currentUser->getEmail(), UI::COLOR_BRIGHT_CYAN);
        UI::printCentered("Role: " + currentUser->getRole(), UI::COLOR_BRIGHT_YELLOW);
        UI::printCentered("Login time: " + Utils::getCurrentDateTime(), UI::COLOR_BRIGHT_WHITE);
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cout << "\n";
        UI::printError("DATABASE ERROR DURING LOGIN");
        UI::printWarning("Database error: " + std::string(e.what()));
        UI::printWarning("Error code: " + std::to_string(e.getErrorCode()));
        return false;
    } catch (const std::exception& e) {
        UI::printError("Login error: " + std::string(e.what()));
        return false;
    } catch (...) {
        UI::printError("Unknown error during login");
        return false;
    }
}

void AuthManager::logout() {
    try {
        if (currentUser) {
            UI::printCentered("Goodbye, " + currentUser->getFullName() + "!", UI::COLOR_BRIGHT_CYAN);
            currentUser.reset();
        }
    } catch (...) {
        UI::printError("Error during logout");
    }
}

User* AuthManager::getCurrentUser() {
    return currentUser.get();
}

bool AuthManager::isLoggedIn() const {
    return currentUser != nullptr;
}

std::string AuthManager::hashPassword(const std::string& password) {
    try {
        if (password.empty()) {
            return "";
        }
        
        // Use OpenSSL SHA256
        unsigned char hash[SHA256_DIGEST_LENGTH];
        SHA256(reinterpret_cast<const unsigned char*>(password.c_str()), 
               password.length(), hash);
        
        // Convert to hex string
        std::ostringstream oss;
        for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i) {
            oss << std::hex << std::setw(2) << std::setfill('0') 
                << static_cast<int>(hash[i]);
        }
        
        return oss.str();
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error hashing password: " << e.what() << std::endl;
        return "";
    } catch (...) {
        std::cerr << "Error hashing password" << std::endl;
        return "";
    }
}

bool AuthManager::validatePasswordStrength(const std::string& password) {
    // Minimum 8 characters
    if (password.length() < 8) {
        UI::printError("Password must be at least 8 characters long");
        return false;
    }
    
    // Check for at least one uppercase, one lowercase, one digit, one special char
    bool hasUpper = false;
    bool hasLower = false;
    bool hasDigit = false;
    bool hasSpecial = false;
    
    for (char c : password) {
        if (std::isupper(c)) hasUpper = true;
        else if (std::islower(c)) hasLower = true;
        else if (std::isdigit(c)) hasDigit = true;
        else if (!std::isspace(c)) hasSpecial = true; // Special char (not space, not alphanumeric)
    }
    
    // Provide specific error messages
    if (!hasUpper) {
        UI::printError("Password must contain at least one uppercase letter (A-Z)");
        return false;
    }
    if (!hasLower) {
        UI::printError("Password must contain at least one lowercase letter (a-z)");
        return false;
    }
    if (!hasDigit) {
        UI::printError("Password must contain at least one number (0-9)");
        return false;
    }
    if (!hasSpecial) {
        UI::printError("Password must contain at least one special character (!@#$%^&* etc.)");
        return false;
    }
    
    return true;
}

bool AuthManager::verifyPassword(const std::string& password, const std::string& hash) {
    try {
        if (password.empty() || hash.empty()) {
            return false;
        }
        
        return hashPassword(password) == hash;
    } catch (...) {
        return false;
    }
}

bool AuthManager::checkSessionTimeout() {
    try {
        if (!currentUser) {
            return true;
        }
        
        // Get timeout from config (default 2 minutes)
        Config* config = Config::getInstance();
        int sessionTimeout = config ? config->SESSION_TIMEOUT_SECONDS : 120; // Default 2 minutes
        
        std::time_t currentTime = std::time(nullptr);
        
        if (currentTime - lastActivityTime > sessionTimeout) {
            UI::printWarning("Session expired. Please login again.");
            logout();
            return true;
        }
        
        return false;
    } catch (...) {
        return false;
    }
}

void AuthManager::updateLastActivity() {
    lastActivityTime = std::time(nullptr);
}

bool AuthManager::isAccountLocked(const std::string& username) {
    try {
        if (!db || !db->isConnected()) {
            return false;
        }
        
        // Check if account is locked AND lock time hasn't expired yet
        std::string query = "SELECT account_locked_until, "
                          "(account_locked_until IS NOT NULL AND account_locked_until > NOW()) as is_locked "
                          "FROM users WHERE username = ?";
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setString(1, username);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res || !res->next()) {
            return false;
        }
        
        // Return true only if currently locked (lock time > NOW)
        return res->getBoolean("is_locked");
        
    } catch (...) {
        return false;
    }
}

void AuthManager::logLoginAttempt(const std::string& username, bool success) {
    try {
        if (!db || !db->isConnected()) {
            return;
        }
        
        if (!success) {
            // Increment failed login attempts
            std::string query = "UPDATE users SET failed_login_attempts = failed_login_attempts + 1 "
                              "WHERE username = ?";
            auto pstmt = db->prepareStatement(query);
            if (pstmt) {
                pstmt->setString(1, username);
                pstmt->executeUpdate();
            }
            
            // Check if should lock account (from config)
            Config* config = Config::getInstance();
            int maxAttempts = config ? config->MAX_LOGIN_ATTEMPTS : 5;
            int lockoutMinutes = config ? config->ACCOUNT_LOCKOUT_MINUTES : 15;
            
            std::string checkQuery = "SELECT failed_login_attempts FROM users WHERE username = ?";
            auto checkStmt = db->prepareStatement(checkQuery);
            if (checkStmt) {
                checkStmt->setString(1, username);
                std::unique_ptr<sql::ResultSet> res(checkStmt->executeQuery());
                
                if (res && res->next()) {
                    int attempts = res->getInt("failed_login_attempts");
                    if (attempts >= maxAttempts) {
                        // Lock account for configured minutes
                        std::ostringstream lockQuery;
                        lockQuery << "UPDATE users SET account_locked_until = "
                                 << "DATE_ADD(NOW(), INTERVAL " << lockoutMinutes << " MINUTE) WHERE username = ?";
                        auto lockStmt = db->prepareStatement(lockQuery.str());
                        if (lockStmt) {
                            lockStmt->setString(1, username);
                            lockStmt->executeUpdate();
                        }
                    }
                }
            }
        }
        
        // Log to activity_logs table (unified logging)
        std::string activityType = success ? "LOGIN_SUCCESS" : "LOGIN_FAILED";
        std::string description = success ? 
            "User " + username + " logged in successfully" : 
            "Failed login attempt for username: " + username;
        
        std::string logQuery = "INSERT INTO activity_logs "
                             "(user_id, username, activity_type, description, ip_address, success) "
                             "VALUES (?, ?, ?, ?, '127.0.0.1', ?)";
        auto logStmt = db->prepareStatement(logQuery);
        if (logStmt) {
            // user_id is NULL for failed logins (we don't have it yet)
            if (currentUser && success) {
                logStmt->setInt(1, currentUser->getUserId());
            } else {
                logStmt->setNull(1, sql::DataType::INTEGER);
            }
            logStmt->setString(2, username);
            logStmt->setString(3, activityType);
            logStmt->setString(4, description);
            logStmt->setBoolean(5, success);
            logStmt->executeUpdate();
        }
        
    } catch (...) {
        // Silently fail - logging shouldn't break authentication
    }
}

bool AuthManager::changePassword(const std::string& oldPassword, const std::string& newPassword) {
    try {
        if (!currentUser) {
            UI::printError("No user logged in");
            return false;
        }
        
        // Verify old password
        if (!verifyPassword(oldPassword, currentUser->getPasswordHash())) {
            UI::printError("Current password is incorrect");
            return false;
        }
        
        // Validate new password
        if (newPassword.length() < 8) {
            UI::printError("New password must be at least 8 characters");
            return false;
        }
        
        // Hash new password
        std::string newHash = hashPassword(newPassword);
        if (newHash.empty()) {
            UI::printError("Failed to hash new password");
            return false;
        }
        
        // Update database
        std::string query = "UPDATE users SET password_hash = ? WHERE user_id = ?";
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare update statement");
            return false;
        }
        
        pstmt->setString(1, newHash);
        pstmt->setInt(2, currentUser->getUserId());
        
        int rowsAffected = pstmt->executeUpdate();
        if (rowsAffected > 0) {
            currentUser->setPasswordHash(newHash);
            UI::printSuccess("Password changed successfully!");
            return true;
        }
        
        return false;
        
    } catch (sql::SQLException& e) {
        UI::printError("Database error: " + std::string(e.what()));
        return false;
    } catch (...) {
        UI::printError("Error changing password");
        return false;
    }
}

bool AuthManager::resetPassword(const std::string& username, const std::string& newPassword) {
    try {
        if (!currentUser) {
            UI::printError("No user logged in");
            return false;
        }
        
        // Check if current user is admin
        std::string role = currentUser->getRole();
        if (role != "Admin" && role != "Superadmin" && role != "Store Manager") {
            UI::printError("Only admins can reset passwords");
            return false;
        }
        
        // Hash new password
        std::string newHash = hashPassword(newPassword);
        if (newHash.empty()) {
            UI::printError("Failed to hash new password");
            return false;
        }
        
        // Update database
        std::string query = "UPDATE users SET password_hash = ?, failed_login_attempts = 0, "
                          "account_locked_until = NULL WHERE username = ?";
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare update statement");
            return false;
        }
        
        pstmt->setString(1, newHash);
        pstmt->setString(2, username);
        
        int rowsAffected = pstmt->executeUpdate();
        if (rowsAffected > 0) {
            UI::printSuccess("Password reset successfully for user: " + username);
            return true;
        }
        
        UI::printError("User not found");
        return false;
        
    } catch (sql::SQLException& e) {
        UI::printError("Database error: " + std::string(e.what()));
        return false;
    } catch (...) {
        UI::printError("Error resetting password");
        return false;
    }
}

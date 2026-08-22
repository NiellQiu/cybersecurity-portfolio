#include "UserManager.h"
#include "AuthManager.h"
#include "Utils.h"
#include <iostream>
#include <iomanip>

UserManager::UserManager(User* user) : db(nullptr), currentUser(user) {
    try {
        db = Database::getInstance();
        if (!db) {
            UI::printError("Failed to get database instance");
        }
    } catch (const std::exception& e) {
        std::cerr << "Error initializing UserManager: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error initializing UserManager" << std::endl;
    }
}

UserManager::~UserManager() {
}

bool UserManager::createUser(const std::string& username, const std::string& password,
                            const std::string& email, const std::string& fullName,
                            UserRole role) {
    try {
        // Check if user has permission
        if (!currentUser) {
            UI::printError("No user logged in");
            return false;
        }
        
        if (!hasManagementPermission(role)) {
            UI::printError("You don't have permission to create this user role");
            return false;
        }
        
        // Validate inputs
        if (!Utils::isValidUsername(username)) {
            UI::printError("Invalid username format (3-50 alphanumeric characters)");
            return false;
        }
        
        if (!AuthManager::validatePasswordStrength(password)) {
            return false;
        }
        
        if (!Utils::isValidEmail(email)) {
            UI::printError("Invalid email format");
            return false;
        }
        
        if (fullName.empty() || fullName.length() > 100) {
            UI::printError("Full name must be 1-100 characters");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // See if username is taken
        std::string checkQuery = "SELECT COUNT(*) as count FROM users WHERE username = ?";
        auto checkStmt = db->prepareStatement(checkQuery);
        if (!checkStmt) {
            UI::printError("Failed to prepare statement");
            return false;
        }
        
        checkStmt->setString(1, username);
        std::unique_ptr<sql::ResultSet> res(checkStmt->executeQuery());
        
        if (res && res->next() && res->getInt("count") > 0) {
            UI::printError("Username already exists");
            return false;
        }
        
        // Hash the password
        std::string passwordHash = AuthManager::hashPassword(password);
        if (passwordHash.empty()) {
            UI::printError("Failed to hash password");
            return false;
        }
        
        // Save to database
        std::string query = "INSERT INTO users (username, password_hash, email, full_name, role) "
                          "VALUES (?, ?, ?, ?, ?)";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare insert statement");
            return false;
        }
        
        User tempUser;
        tempUser.setRole(role);
        
        pstmt->setString(1, username);
        pstmt->setString(2, passwordHash);
        pstmt->setString(3, email);
        pstmt->setString(4, fullName);
        pstmt->setString(5, tempUser.getRoleString());
        
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("User created successfully!");
            return true;
        }
        
        UI::printError("Failed to create user");
        return false;
        
    } catch (sql::SQLException& e) {
        UI::printError("Database error creating user: " + std::string(e.what()));
        return false;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error creating user: " << e.what() << std::endl;
        return false;
    } catch (const std::exception& e) {
        std::cerr << "Error creating user: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Unknown error creating user" << std::endl;
        return false;
    }
}

bool UserManager::updateUser(int userId, const std::string& email,
                            const std::string& fullName, UserRole role) {
    try {
        if (!currentUser) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (userId <= 0) {
            UI::printError("Invalid user ID");
            return false;
        }
        
        if (!Utils::isValidEmail(email)) {
            UI::printError("Invalid email format");
            return false;
        }
        
        if (fullName.empty() || fullName.length() > 100) {
            UI::printError("Invalid full name");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Get the user we're trying to update
        auto targetUser = getUserById(userId);
        if (!targetUser) {
            UI::printError("User not found");
            return false;
        }
        
        // Check if current user has permission to manage the target user's current role
        if (!hasManagementPermission(targetUser->getRoleEnum())) {
            UI::printError("Permission denied: You cannot modify users with this role");
            return false;
        }
        
        // Check if current user has permission to assign the new role
        if (!hasManagementPermission(role)) {
            UI::printError("Permission denied: You cannot assign this role");
            return false;
        }
        
        User tempUser;
        tempUser.setRole(role);
        
        std::string query = "UPDATE users SET email = ?, full_name = ?, role = ? "
                          "WHERE user_id = ?";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare statement");
            return false;
        }
        
        pstmt->setString(1, email);
        pstmt->setString(2, fullName);
        pstmt->setString(3, tempUser.getRoleString());
        pstmt->setInt(4, userId);
        
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("User updated successfully!");
            return true;
        }
        
        UI::printError("User not found or not updated");
        return false;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error updating user: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error updating user" << std::endl;
        return false;
    }
}

bool UserManager::deactivateUser(int userId) {
    try {
        if (!currentUser) {
            UI::printError("No user logged in");
            return false;
        }
        
        if (userId <= 0) {
            UI::printError("Invalid user ID");
            return false;
        }
        
        if (userId == currentUser->getUserId()) {
            UI::printError("Cannot deactivate your own account");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Get target user's role to check permissions
        auto targetUser = getUserById(userId);
        if (!targetUser) {
            UI::printError("User not found");
            return false;
        }
        
        // Check if current user has permission to manage this role
        if (!hasManagementPermission(targetUser->getRoleEnum())) {
            UI::printError("Permission denied: You cannot deactivate users with this role");
            return false;
        }
        
        // Soft delete (just mark as inactive)
        std::string query = "UPDATE users SET is_active = FALSE WHERE user_id = ?";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare statement");
            return false;
        }
        
        pstmt->setInt(1, userId);
        
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("User deactivated successfully!");
            return true;
        }
        
        UI::printError("User not found");
        return false;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error deactivating user: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error deactivating user" << std::endl;
        return false;
    }
}

bool UserManager::hardDeleteUser(int userId) {
    try {
        if (!currentUser) {
            UI::printError("No user logged in");
            return false;
        }
        
        if (userId <= 0) {
            UI::printError("Invalid user ID");
            return false;
        }
        
        if (userId == currentUser->getUserId()) {
            UI::printError("Cannot delete your own account");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Get target user's role to check permissions
        auto targetUser = getUserById(userId);
        if (!targetUser) {
            UI::printError("User not found");
            return false;
        }
        
        // Check if current user has permission to manage this role
        if (!hasManagementPermission(targetUser->getRoleEnum())) {
            UI::printError("Permission denied: You cannot delete users with this role");
            return false;
        }
        
        // Hard delete - permanently removes user and related data
        // WARNING: This permanently deletes sales, transactions, and logs
        std::string query = "DELETE FROM users WHERE user_id = ?";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare statement");
            return false;
        }
        
        pstmt->setInt(1, userId);
        
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("User permanently deleted! All related data has been removed.");
            return true;
        }
        
        UI::printError("User not found");
        return false;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error deleting user: " << e.what() << std::endl;
        UI::printError("Failed to delete user. Check if user has related records.");
        return false;
    } catch (...) {
        std::cerr << "Error deleting user" << std::endl;
        return false;
    }
}

User* UserManager::getCurrentUser() const {
    return currentUser;
}

std::unique_ptr<User> UserManager::getUserById(int userId) {
    try {
        if (userId <= 0) {
            UI::printError("Invalid user ID");
            return nullptr;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return nullptr;
        }
        
        std::string query = "SELECT user_id, username, email, full_name, role, is_active "
                          "FROM users WHERE user_id = ?";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return nullptr;
        }
        
        pstmt->setInt(1, userId);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res || !res->next()) {
            return nullptr;
        }
        
        auto user = std::make_unique<User>();
        user->setUserId(res->getInt("user_id"));
        user->setUsername(res->getString("username"));
        user->setEmail(res->getString("email"));
        user->setFullName(res->getString("full_name"));
        user->setRole(User::stringToRole(res->getString("role")));
        user->setIsActive(res->getBoolean("is_active"));
        
        return user;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error getting user: " << e.what() << std::endl;
        return nullptr;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        return nullptr;
    } catch (...) {
        std::cerr << "Error getting user" << std::endl;
        return nullptr;
    }
}

std::string UserManager::getUserPasswordHash(int userId) {
    try {
        if (userId <= 0) {
            return "";
        }
        
        if (!db || !db->isConnected()) {
            return "";
        }
        
        std::string query = "SELECT password_hash FROM users WHERE user_id = ?";
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return "";
        }
        
        pstmt->setInt(1, userId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res || !res->next()) {
            return "";
        }
        
        return res->getString("password_hash");
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error getting password hash: " << e.what() << std::endl;
        return "";
    } catch (...) {
        std::cerr << "Error getting password hash" << std::endl;
        return "";
    }
}

std::unique_ptr<User> UserManager::getUserByUsername(const std::string& username) {
    try {
        if (!Utils::isValidUsername(username)) {
            return nullptr;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return nullptr;
        }
        
        std::string query = "SELECT user_id, username, email, full_name, role, is_active "
                          "FROM users WHERE username = ?";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return nullptr;
        }
        
        pstmt->setString(1, username);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res || !res->next()) {
            return nullptr;
        }
        
        auto user = std::make_unique<User>();
        user->setUserId(res->getInt("user_id"));
        user->setUsername(res->getString("username"));
        user->setEmail(res->getString("email"));
        user->setFullName(res->getString("full_name"));
        user->setRole(User::stringToRole(res->getString("role")));
        user->setIsActive(res->getBoolean("is_active"));
        
        return user;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return nullptr;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        return nullptr;
    } catch (...) {
        return nullptr;
    }
}

std::vector<std::unique_ptr<User>> UserManager::getAllUsers() {
    std::vector<std::unique_ptr<User>> users;
    
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return users;
        }
        
        std::string query = "SELECT user_id, username, email, full_name, role, is_active "
                          "FROM users ORDER BY user_id ASC";
        
        auto res = db->executeQuery(query);
        
        if (!res) {
            return users;
        }
        
        while (res->next()) {
            auto user = std::make_unique<User>();
            user->setUserId(res->getInt("user_id"));
            user->setUsername(res->getString("username"));
            user->setEmail(res->getString("email"));
            user->setFullName(res->getString("full_name"));
            user->setRole(User::stringToRole(res->getString("role")));
            user->setIsActive(res->getBoolean("is_active"));
            
            users.push_back(std::move(user));
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        users.clear();
    } catch (...) {
        std::cerr << "Error getting users" << std::endl;
    }
    
    return users;
}

std::vector<std::unique_ptr<User>> UserManager::searchUsers(const std::string& searchTerm) {
    std::vector<std::unique_ptr<User>> users;
    
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return users;
        }
        
        std::string query = "SELECT user_id, username, email, full_name, role, is_active "
                          "FROM users "
                          "WHERE username LIKE ? OR email LIKE ? OR full_name LIKE ? "
                          "ORDER BY user_id ASC";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return users;
        }
        
        std::string searchPattern = "%" + Utils::sanitizeInput(searchTerm) + "%";
        pstmt->setString(1, searchPattern);
        pstmt->setString(2, searchPattern);
        pstmt->setString(3, searchPattern);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        while (res && res->next()) {
            auto user = std::make_unique<User>();
            user->setUserId(res->getInt("user_id"));
            user->setUsername(res->getString("username"));
            user->setEmail(res->getString("email"));
            user->setFullName(res->getString("full_name"));
            user->setRole(User::stringToRole(res->getString("role")));
            user->setIsActive(res->getBoolean("is_active"));
            
            users.push_back(std::move(user));
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        users.clear();
    } catch (...) {
        std::cerr << "Error searching users" << std::endl;
    }
    
    return users;
}

std::vector<std::unique_ptr<User>> UserManager::getUsersByRole(UserRole role) {
    std::vector<std::unique_ptr<User>> users;
    
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return users;
        }
        
        User tempUser;
        tempUser.setRole(role);
        
        std::string query = "SELECT user_id, username, email, full_name, role, is_active "
                          "FROM users WHERE role = ? ORDER BY user_id ASC";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return users;
        }
        
        pstmt->setString(1, tempUser.getRoleString());
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res) {
            return users;
        }
        
        while (res->next()) {
            auto user = std::make_unique<User>();
            user->setUserId(res->getInt("user_id"));
            user->setUsername(res->getString("username"));
            user->setEmail(res->getString("email"));
            user->setFullName(res->getString("full_name"));
            user->setRole(User::stringToRole(res->getString("role")));
            user->setIsActive(res->getBoolean("is_active"));
            
            users.push_back(std::move(user));
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        users.clear();
    } catch (...) {
        std::cerr << "Error getting users by role" << std::endl;
    }
    
    return users;
}

bool UserManager::changePassword(int userId, const std::string& oldPassword,
                                const std::string& newPassword) {
    try {
        if (userId <= 0) {
            UI::printError("Invalid user ID");
            return false;
        }
        
        if (!AuthManager::validatePasswordStrength(newPassword)) {
            return false;
        }
        
        if (oldPassword == newPassword) {
            UI::printError("New password must be different from old password");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Verify old password
        std::string getQuery = "SELECT password_hash FROM users WHERE user_id = ?";
        auto getStmt = db->prepareStatement(getQuery);
        if (!getStmt) {
            return false;
        }
        
        getStmt->setInt(1, userId);
        std::unique_ptr<sql::ResultSet> res(getStmt->executeQuery());
        
        if (!res || !res->next()) {
            UI::printError("User not found");
            return false;
        }
        
        std::string currentHash = res->getString("password_hash");
        std::string oldHash = AuthManager::hashPassword(oldPassword);
        
        if (currentHash != oldHash) {
            UI::printError("Current password is incorrect");
            return false;
        }
        
        // Update password
        std::string newHash = AuthManager::hashPassword(newPassword);
        
        std::string updateQuery = "UPDATE users SET password_hash = ? WHERE user_id = ?";
        auto updateStmt = db->prepareStatement(updateQuery);
        if (!updateStmt) {
            return false;
        }
        
        updateStmt->setString(1, newHash);
        updateStmt->setInt(2, userId);
        
        int result = updateStmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("Password changed successfully!");
            return true;
        }
        
        return false;
        
    } catch (sql::SQLException& e) {
        UI::printError("Database error changing password: " + std::string(e.what()));
        return false;
    } catch (...) {
        std::cerr << "Error changing password" << std::endl;
        return false;
    }
}

bool UserManager::resetPassword(int userId, const std::string& newPassword) {
    try {
        if (!currentUser || (currentUser->getRoleEnum() != UserRole::SUPERADMIN && 
                            currentUser->getRoleEnum() != UserRole::ADMIN)) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (userId <= 0) {
            UI::printError("Invalid user ID");
            return false;
        }
        
        if (!AuthManager::validatePasswordStrength(newPassword)) {
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Get target user's role to check permissions
        auto targetUser = getUserById(userId);
        if (!targetUser) {
            UI::printError("User not found");
            return false;
        }
        
        // Check if current user has permission to manage this role
        if (!hasManagementPermission(targetUser->getRoleEnum())) {
            UI::printError("Permission denied: You cannot reset password for users with this role");
            return false;
        }
        
        std::string newHash = AuthManager::hashPassword(newPassword);
        
        std::string query = "UPDATE users SET password_hash = ? WHERE user_id = ?";
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setString(1, newHash);
        pstmt->setInt(2, userId);
        
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("Password reset successfully!");
            return true;
        }
        
        return false;
        
    } catch (sql::SQLException& e) {
        UI::printError("Database error resetting password: " + std::string(e.what()));
        return false;
    } catch (...) {
        std::cerr << "Error resetting password" << std::endl;
        return false;
    }
}

bool UserManager::toggle2FA(int userId, bool enable) {
    try {
        if (!currentUser) {
            UI::printError("No user logged in");
            return false;
        }
        
        if (userId <= 0) {
            UI::printError("Invalid user ID");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // TODO: Add proper 2FA later
        // Old 2FA was insecure so it's disabled
        UI::printWarning("2FA feature not available (security reasons)");
        return false;
        
    } catch (sql::SQLException& e) {
        UI::printError("Database error toggling 2FA: " + std::string(e.what()));
        return false;
    } catch (...) {
        std::cerr << "Error toggling 2FA" << std::endl;
        return false;
    }
}

bool UserManager::toggleUserStatus(int userId, bool active) {
    try {
        if (!currentUser || (currentUser->getRoleEnum() != UserRole::SUPERADMIN && 
                            currentUser->getRoleEnum() != UserRole::ADMIN)) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (userId <= 0) {
            UI::printError("Invalid user ID");
            return false;
        }
        
        if (userId == currentUser->getUserId()) {
            UI::printError("Cannot change your own status");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Get target user's role to check permissions
        auto targetUser = getUserById(userId);
        if (!targetUser) {
            UI::printError("User not found");
            return false;
        }
        
        // Check if current user has permission to manage this role
        if (!hasManagementPermission(targetUser->getRoleEnum())) {
            UI::printError("Permission denied: You cannot change status of users with this role");
            return false;
        }
        
        std::string query = "UPDATE users SET is_active = ? WHERE user_id = ?";
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setBoolean(1, active);
        pstmt->setInt(2, userId);
        
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("User " + std::string(active ? "activated" : "deactivated") + " successfully!");
            return true;
        }
        
        return false;
        
    } catch (sql::SQLException& e) {
        UI::printError("Database error toggling user status: " + std::string(e.what()));
        return false;
    } catch (...) {
        std::cerr << "Error toggling user status" << std::endl;
        return false;
    }
}

bool UserManager::unlockUserAccount(int userId) {
    try {
        if (!currentUser || (currentUser->getRoleEnum() != UserRole::SUPERADMIN && 
                            currentUser->getRoleEnum() != UserRole::ADMIN)) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (userId <= 0) {
            UI::printError("Invalid user ID");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Get target user's role to check permissions
        auto targetUser = getUserById(userId);
        if (!targetUser) {
            UI::printError("User not found");
            return false;
        }
        
        // Check if current user has permission to manage this role
        if (!hasManagementPermission(targetUser->getRoleEnum())) {
            UI::printError("Permission denied: You cannot unlock accounts with this role");
            return false;
        }
        
        // Clear failed login attempts and unlock time
        std::string query = "UPDATE users SET failed_login_attempts = 0, "
                          "account_locked_until = NULL WHERE user_id = ?";
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setInt(1, userId);
        
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("User account unlocked successfully! Failed login attempts cleared.");
            return true;
        } else {
            UI::printWarning("User not found or already unlocked");
            return false;
        }
        
    } catch (sql::SQLException& e) {
        UI::printError("Database error unlocking user account: " + std::string(e.what()));
        return false;
    } catch (...) {
        std::cerr << "Error unlocking user account" << std::endl;
        return false;
    }
}

bool UserManager::hasManagementPermission(UserRole targetRole) {
    try {
        if (!currentUser) {
            return false;
        }
        
        UserRole currentRole = currentUser->getRoleEnum();
        
        // Superadmin can manage all roles
        if (currentRole == UserRole::SUPERADMIN) {
            return true;
        }
        
        // Admin can manage Sales Associates and Store Managers
        if (currentRole == UserRole::ADMIN) {
            if (targetRole == UserRole::SALES_ASSOCIATE || 
                targetRole == UserRole::STORE_MANAGER) {
                return true;
            }
        }
        
        return false;
    } catch (...) {
        return false;
    }
}

void UserManager::displayUsers(const std::vector<std::unique_ptr<User>>& users) {
    try {
        if (users.empty()) {
            UI::printWarning("No users found.");
            return;
        }
        
        std::vector<std::string> headers = {"ID", "Username", "Full Name", "Email", "Role", "Status"};
        std::vector<int> widths = {5, 18, 23, 28, 16, 10};
        
        UI::printHeaderForTable("USER LIST", widths);
        Utils::printTableHeader(headers, widths);
        
        int displayId = 1; // Sequential ID: 1, 2, 3... (auto-refreshes on delete)
        for (const auto& user : users) {
            if (!user) continue;
            
            std::vector<std::string> row = {
                std::to_string(displayId++),  // Sequential ID only (database ID hidden)
                user->getUsername(),
                user->getFullName(),
                user->getEmail(),
                user->getRoleString(),
                user->getIsActive() ? "Active" : "Inactive"
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        UI::printCentered("Total users: " + std::to_string(users.size()));
        
    } catch (...) {
        std::cerr << "Error displaying users" << std::endl;
    }
}

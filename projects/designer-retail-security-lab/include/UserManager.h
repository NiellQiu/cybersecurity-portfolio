#ifndef USER_MANAGER_H
#define USER_MANAGER_H

#include "User.h"
#include "Database.h"
#include <vector>
#include <memory>

// User management and role-based access control
class UserManager {
private:
    Database* db;
    User* currentUser;
    
public:
    UserManager(User* user);
    ~UserManager();
    
    // Create new user account (admin only)
    bool createUser(const std::string& username, const std::string& password,
                   const std::string& email, const std::string& fullName,
                   UserRole role);
    
    // Update user profile information
    bool updateUser(int userId, const std::string& email, 
                   const std::string& fullName, UserRole role);
    
    // Soft delete - marks user as inactive
    bool deactivateUser(int userId);
    
    // Hard delete - permanently removes user and all related records
    bool hardDeleteUser(int userId);
    
    // Returns the currently authenticated user
    User* getCurrentUser() const;
    
    // Retrieve user by ID
    std::unique_ptr<User> getUserById(int userId);
    
    // Get password hash for verification purposes
    std::string getUserPasswordHash(int userId);
    
    // Retrieve user by username
    std::unique_ptr<User> getUserByUsername(const std::string& username);
    
    // Get all active users
    std::vector<std::unique_ptr<User>> getAllUsers();
    
    // Get users filtered by role
    std::vector<std::unique_ptr<User>> getUsersByRole(UserRole role);
    
    // Search users by username, email, or full name
    std::vector<std::unique_ptr<User>> searchUsers(const std::string& searchTerm);
    
    // User changes their own password (requires old password)
    bool changePassword(int userId, const std::string& oldPassword, 
                       const std::string& newPassword);
    
    // Admin password reset (no old password required)
    bool resetPassword(int userId, const std::string& newPassword);
    
    // Enable/disable two-factor authentication
    bool toggle2FA(int userId, bool enable);
    
    // Activate or deactivate user account
    bool toggleUserStatus(int userId, bool active);
    
    // Unlock account after failed login attempts
    bool unlockUserAccount(int userId);
    
    // Check if current user has permission to manage target role
    bool hasManagementPermission(UserRole targetRole);
    
    // Display users in formatted table
    void displayUsers(const std::vector<std::unique_ptr<User>>& users);
};

#endif // USER_MANAGER_H

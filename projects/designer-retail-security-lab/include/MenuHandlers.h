#ifndef MENU_HANDLERS_H
#define MENU_HANDLERS_H

#include "UserManager.h"
#include "CustomerManager.h"
#include "InventoryManager.h"
#include "SalesModule.h"
#include "ReportingModule.h"
#include "AuthManager.h"
#include "User.h"
#include "Product.h"

// Menu handlers - moved these out of main.cpp to keep things organized
class MenuHandlers {
private:
    static AuthManager* globalAuthManager;  // Global auth manager for timeout handling
    
public:
    // Set global auth manager for input timeout handling
    static void setAuthManager(AuthManager* authManager);
    
    // User management menu (only admins can access)
    static void handleUserManagement(UserManager& userManager, AuthManager* authManager = nullptr);
    
    // Inventory stuff
    static void handleInventoryManagement(InventoryManager& invManager, AuthManager* authManager = nullptr);
    
    // Customer management
    static void handleCustomerManagement(CustomerManager& customerManager, AuthManager* authManager = nullptr);
    
    // Sales/checkout processing
    static void handleSalesProcessing(SalesModule& salesModule, User* currentUser, AuthManager* authManager = nullptr);
    
    // Coupon management (used in sales processing)
    static void handleCouponManagement(SalesModule& salesModule, User* currentUser);
    
    // Reports and analytics
    static void handleReporting(ReportingModule& reportingModule, AuthManager* authManager = nullptr);
    
    // AI features (analytics + forecasting)
    static void handleAIFeatures(User* currentUser, AuthManager* authManager = nullptr);
    
    // Get user input with basic validation
    static std::string getInput(const std::string& prompt);
    
    // Get integer input, optionally check min/max range
    static int getIntInput(const std::string& prompt, int min = -1, int max = -1);
    
    // Get decimal input with range check
    static double getDoubleInput(const std::string& prompt, double min = 0.0, double max = 999999.99);
    
    // Check for timeout and handle auto-logout
    static bool checkTimeout(int value);
    
    // Show export menu and get user choice (1=CSV, 2=Text, 3=No)
    static int getExportChoice();
    
    // Let user pick from common suppliers or type custom
    static std::string selectSupplier();
    
    // Print menu header (centered with colors)
    static void printMenuHeader(const std::string& title);
    
    // Print menu options list
    static void printMenuOptions(const std::vector<std::string>& options);
    
    // Print section title
    static void printSectionTitle(const std::string& title);
    
    // Convert display number (1, 2, 3...) to actual user ID from list
    // Returns -1 if not found
    static int getUserIdFromSequential(const std::vector<std::unique_ptr<User>>& users, int sequentialNum);
    
    // Same as above but for products
    static int getProductIdFromSequential(const std::vector<std::unique_ptr<Product>>& products, int sequentialNum);
    
    // Same as above but for customers
    static int getCustomerIdFromSequential(const std::vector<Customer>& customers, int sequentialNum);
    
    // Common password change handler (used in multiple places)
    static void handleChangePassword(UserManager& userManager, User* currentUser);
};

#endif // MENU_HANDLERS_H

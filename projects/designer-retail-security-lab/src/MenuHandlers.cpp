#include "MenuHandlers.h"
#include "AIForecasting.h"
#include "AIAnalytics.h"
#include "CouponManager.h"
#include "Utils.h"
#include "Database.h"
#include "Config.h"
#include "Constants.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <limits>
#include <ctime>

#ifdef _WIN32
    #include <conio.h>
    #include <windows.h>
#else
    #include <sys/select.h>
    #include <termios.h>
    #include <unistd.h>
    #include <fcntl.h>
#endif

// Static member initialization
AuthManager* MenuHandlers::globalAuthManager = nullptr;

void MenuHandlers::setAuthManager(AuthManager* authManager) {
    globalAuthManager = authManager;
}

// Helper function to check if key is available (non-blocking)
static bool hasKeyInput() {
    #ifdef _WIN32
        return _kbhit() != 0;
    #else
        fd_set readfds;
        struct timeval timeout;
        FD_ZERO(&readfds);
        FD_SET(STDIN_FILENO, &readfds);
        timeout.tv_sec = 0;
        timeout.tv_usec = 0;
        return select(STDIN_FILENO + 1, &readfds, nullptr, nullptr, &timeout) > 0;
    #endif
}

// Helper function to get a character (non-blocking, returns -1 if no input)
static int getCharNonBlocking() {
    #ifdef _WIN32
        if (_kbhit()) {
            return _getch();
        }
        return -1;
    #else
        if (hasKeyInput()) {
            return getchar();
        }
        return -1;
    #endif
}

// Option C: Stable timeout-aware input with true idle detection
// Uses polling to check timeout while preserving UI formatting
static std::string getInputWithTimeout(const std::string& prompt, int timeoutSeconds, AuthManager* authManager) {
    std::time_t startTime = std::time(nullptr);
    std::time_t lastActivityTime = std::time(nullptr);
    
    // Display prompt normally (preserves UI formatting)
    std::cout << prompt;
    std::cout.flush();
    
    // Polling loop: Check for timeout every second while waiting for input
    // This provides true idle detection without breaking UI
    while (true) {
        // Check if user is typing (any key pressed)
        if (hasKeyInput()) {
            lastActivityTime = std::time(nullptr);  // Reset timeout on any input
            // User is typing, break out of polling and read input normally
            break;
        }
        
        // Check timeout (2 minutes of no input)
        std::time_t currentTime = std::time(nullptr);
        if (currentTime - lastActivityTime >= timeoutSeconds) {
            // Timeout expired - logout user
            if (authManager && authManager->isLoggedIn()) {
                std::cout << "\n\n";
                UI::printWarning("Session expired due to inactivity. Please login again.");
                authManager->logout();
                return "__TIMEOUT__";  // Special return value to indicate timeout
            }
        }
        
        // Small delay to avoid CPU spinning (check every 100ms)
        #ifdef _WIN32
            Sleep(100);  // Windows: 100ms delay
        #else
            usleep(100000);  // Linux/Mac: 100ms delay (100000 microseconds)
        #endif
    }
    
    // User started typing - use standard getline to preserve UI formatting
    std::string input;
    std::getline(std::cin, input);
    
    // Update activity time on successful input
    if (authManager && authManager->isLoggedIn()) {
        authManager->updateLastActivity();
    }
    
    return input;
}

void MenuHandlers::handleUserManagement(UserManager& userManager, AuthManager* authManager) {
    try {
        Utils::clearScreen();
        UI::printHeader("USER MANAGEMENT", 60);
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. " << UI::ICON_VIEW << " View All Users" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. " << UI::ICON_SEARCH << " Search Users" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. " << UI::ICON_CREATE << " Create New User" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. " << UI::ICON_UPDATE << " Update User" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "5. " << UI::ICON_DELETE << " Delete User" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "6. " << UI::ICON_PASSWORD << " Reset User Password" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "7. " << UI::ICON_UPDATE << " Activate/Deactivate User Account" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "8. " << UI::ICON_UPDATE << " Unlock User Account (Clear Failed Logins)" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. " << UI::ICON_LOGOUT << " Back to Main Menu" << UI::COLOR_RESET << std::endl;
        UI::printLine('=', 60);
        std::cout << std::endl;  // Add spacing before prompt
        
        int choice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 8);
        
        switch (choice) {
            case 0:
                return;
                
            case 1: {
                auto users = userManager.getAllUsers();
                userManager.displayUsers(users);
                Utils::pause();
                break;
            }
            
            case 2: {
                // Display all users first for reference
                UI::printSectionTitle("=== All Users ===");
                auto allUsers = userManager.getAllUsers();
                userManager.displayUsers(allUsers);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Search Users ===");
                UI::printInfo("Search by username, email, or full name");
                UI::printInfo("Enter search term to filter the list above, or press Enter to see all");
                std::string searchTerm = getInput("Search term (or press Enter for all): ");
                
                if (searchTerm.empty()) {
                    // Show all users if no search term
                    UI::printInfo("Showing all users:");
                    userManager.displayUsers(allUsers);
                } else {
                    auto users = userManager.searchUsers(searchTerm);
                    if (users.empty()) {
                        UI::printWarning("No users found matching: " + searchTerm);
                    } else {
                        UI::printSuccess("Found " + std::to_string(users.size()) + " user(s) matching: " + searchTerm);
                        userManager.displayUsers(users);
                    }
                }
                Utils::pause();
                break;
            }
            
            case 3: {
                // Display all users first for reference
                auto users = userManager.getAllUsers();
                userManager.displayUsers(users);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Create New User ===");
                UI::printInfo("Enter 0 at any prompt to cancel");
                
                // Step 1: Get and validate username (stay on this field until valid)
                std::string username;
                while (true) {
                    username = getInput("Username: ");
                    if (username == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    // Validate username length
                    if (username.length() < 3 || username.length() > 50) {
                        UI::printError("Username must be 3-50 characters. Please try again.");
                        continue;  // Stay on username field
                    }
                    
                    // Validate username format
                    if (!Utils::isValidUsername(username)) {
                        UI::printError("Invalid username format. Use only letters, numbers, and underscores. Please try again.");
                        continue;  // Stay on username field
                    }
                    
                    break;  // Valid username, proceed to password
                }
                
                if (username == "0") break;  // User cancelled
                
                // Step 2: Get and validate password (stay on this field until valid)
                std::string password;
                while (true) {
                    std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_YELLOW << "Password: " << UI::COLOR_RESET;
                    password = Utils::getPasswordInput();
                    std::cout << std::endl;
                    
                    if (password == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    // Validate password strength
                    if (!AuthManager::validatePasswordStrength(password)) {
                        continue;  // Stay on password field
                    }
                    
                    break;  // Valid password, proceed to email
                }
                
                if (password == "0") break;  // User cancelled
                
                // Step 3: Get and validate email (stay on this field until valid)
                std::string email;
                while (true) {
                    email = getInput("Email: ");
                    if (email == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    // Validate email format
                    if (!Utils::isValidEmail(email)) {
                        UI::printError("Invalid email format. Please try again.");
                        UI::printTip("Example: user@example.com");
                        continue;  // Stay on email field, don't revert to username/password
                    }
                    
                    break;  // Valid email, proceed to full name
                }
                
                if (email == "0") break;  // User cancelled
                
                // Step 4: Get and validate full name (stay on this field until valid)
                std::string fullName;
                while (true) {
                    fullName = getInput("Full Name: ");
                    if (fullName == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    // Validate full name length
                    if (fullName.empty() || fullName.length() > 100) {
                        UI::printError("Full name must be 1-100 characters. Please try again.");
                        continue;  // Stay on full name field
                    }
                    
                    break;  // Valid full name, proceed to role selection
                }
                
                if (fullName == "0") break;  // User cancelled
                
                // Step 5: Select role
                UI::printSectionTitle("=== Select Role ===");
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. Superadmin" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. Admin" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. Sales Associate" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. Store Manager" << UI::COLOR_RESET << std::endl;
                
                int roleChoice = getIntInput("Role: ", 1, 4);
                if (roleChoice == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                UserRole role;
                switch (roleChoice) {
                    case 1: role = UserRole::SUPERADMIN; break;
                    case 2: role = UserRole::ADMIN; break;
                    case 3: role = UserRole::SALES_ASSOCIATE; break;
                    case 4: role = UserRole::STORE_MANAGER; break;
                    default: role = UserRole::SALES_ASSOCIATE; break;
                }
                
                // Step 6: Attempt to create user (only database errors would fail here)
                if (userManager.createUser(username, password, email, fullName, role)) {
                    Utils::pause();
                }
                break;
            }
            
            case 4: {
                // Display all users first
                auto users = userManager.getAllUsers();
                userManager.displayUsers(users);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Update User ===");
                UI::printInfo("Enter 0 to cancel");
                int userId = getIntInput("Enter User ID to update: ", 0);
                if (userId == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Step 1: Get and validate email (stay on this field until valid)
                std::string email;
                while (true) {
                    email = getInput("New Email: ");
                    if (email == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    // Validate email format
                    if (!Utils::isValidEmail(email)) {
                        UI::printError("Invalid email format. Please try again.");
                        UI::printTip("Example: user@example.com");
                        continue;  // Stay on email field
                    }
                    
                    break;  // Valid email, proceed to full name
                }
                
                if (email == "0") break;  // User cancelled
                
                // Step 2: Get and validate full name (stay on this field until valid)
                std::string fullName;
                while (true) {
                    fullName = getInput("New Full Name: ");
                    if (fullName == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    // Validate full name length
                    if (fullName.empty() || fullName.length() > 100) {
                        UI::printError("Full name must be 1-100 characters. Please try again.");
                        continue;  // Stay on full name field
                    }
                    
                    break;  // Valid full name, proceed to role selection
                }
                
                if (fullName == "0") break;  // User cancelled
                
                // Step 3: Select role
                UI::printSectionTitle("=== Select New Role ===");
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. Superadmin" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. Admin" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. Sales Associate" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. Store Manager" << UI::COLOR_RESET << std::endl;
                
                int roleChoice = getIntInput("Role: ", 1, 4);
                if (roleChoice == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                UserRole role;
                switch (roleChoice) {
                    case 1: role = UserRole::SUPERADMIN; break;
                    case 2: role = UserRole::ADMIN; break;
                    case 3: role = UserRole::SALES_ASSOCIATE; break;
                    case 4: role = UserRole::STORE_MANAGER; break;
                    default: role = UserRole::SALES_ASSOCIATE; break;
                }
                
                // Step 4: Attempt to update user
                if (userManager.updateUser(userId, email, fullName, role)) {
                    Utils::pause();
                }
                break;
            }
            
            case 5: {
                // Display all users first
                auto users = userManager.getAllUsers();
                userManager.displayUsers(users);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Delete User ===");
                int idSelection = getIntInput("Enter User ID to delete (1-" + std::to_string(users.size()) + ") or 0 to cancel: ", 0, static_cast<int>(users.size()));
                if (idSelection == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Validate ID selection
                if (idSelection < 1 || idSelection > static_cast<int>(users.size())) {
                    UI::printError("Invalid ID!");
                    Utils::pause();
                    break;
                }
                
                // Map display ID to actual database ID
                int actualUserId = users[static_cast<size_t>(idSelection) - 1]->getUserId();
                std::string username = users[static_cast<size_t>(idSelection) - 1]->getUsername();
                
                // Show which user is being deleted
                UI::printInfo("Selected: User #" + std::to_string(idSelection) + " - " + username);
                std::cout << "\n";
                
                // Strong confirmation for permanent delete
                UI::printLine('=', 80);
                UI::printCentered("⚠️  PERMANENT DELETE WARNING  ⚠️", UI::COLOR_BRIGHT_RED + UI::COLOR_BOLD);
                UI::printLine('=', 80);
                UI::printError("This will permanently delete ALL data associated with this user:");
                UI::printError("  • User account and profile");
                UI::printError("  • Sales transactions history");
                UI::printError("  • Activity logs");
                UI::printError("  • This action CANNOT be undone!");
                std::cout << "\n";
                
                std::string confirm = getInput("Type 'DELETE' to confirm (or anything else to cancel): ");
                
                if (confirm == "DELETE") {
                    UI::printInfo("Processing deletion...");
                    if (userManager.hardDeleteUser(actualUserId)) {
                        UI::printSuccess("User permanently deleted from system.");
                    } else {
                        UI::printError("Failed to delete user.");
                    }
                } else {
                    UI::printInfo("Delete operation cancelled. No changes made.");
                }
                Utils::pause();
                break;
            }
            
            case 6: {
                // Display all users first
                auto users = userManager.getAllUsers();
                userManager.displayUsers(users);
                std::cout << "\n";
                
                UI::printInfo("Enter 0 to cancel");
                int userId = getIntInput("Enter User ID: ", 0);
                if (userId == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_YELLOW << "New Password: " << UI::COLOR_RESET;
                std::string newPassword = Utils::getPasswordInput();
                std::cout << std::endl;  // Add newline after password input
                
                userManager.resetPassword(userId, newPassword);
                Utils::pause();
                break;
            }
            
            case 7: {
                // Display all users first
                auto users = userManager.getAllUsers();
                userManager.displayUsers(users);
                std::cout << "\n";
                
                UI::printInfo("Enter 0 to cancel");
                int userId = getIntInput("Enter User ID: ", 0);
                if (userId == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                UI::printSectionTitle("=== Select Action ===");
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. Activate Account" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. Deactivate Account" << UI::COLOR_RESET << std::endl;
                
                int action = getIntInput("Action: ", 1, 2);
                bool activate = (action == 1);
                
                std::string confirm = getInput("Are you sure? (yes/no): ");
                if (Utils::toLowerCase(confirm) == "yes") {
                    userManager.toggleUserStatus(userId, activate);
                }
                Utils::pause();
                break;
            }
            
            case 8: {
                // Display all users first
                auto users = userManager.getAllUsers();
                userManager.displayUsers(users);
                std::cout << "\n";
                
                UI::printInfo("Enter 0 to cancel");
                int userId = getIntInput("Enter User ID: ", 0);
                if (userId == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                std::string confirm = getInput("Clear all failed login attempts and unlock? (yes/no): ");
                if (Utils::toLowerCase(confirm) == "yes") {
                    userManager.unlockUserAccount(userId);
                }
                Utils::pause();
                break;
            }
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error in user management: " << e.what() << std::endl;
        Utils::pause();
    } catch (...) {
        std::cerr << "Unknown error in user management" << std::endl;
        Utils::pause();
    }
}

void MenuHandlers::handleInventoryManagement(InventoryManager& invManager, AuthManager* authManager) {
    try {
        Utils::clearScreen();
        UI::printHeader("INVENTORY MANAGEMENT", 60);
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. " << UI::ICON_VIEW << " View All Products" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. " << UI::ICON_CREATE << " Add New Product" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. " << UI::ICON_UPDATE << " Update Product" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. " << UI::ICON_DELETE << " Delete Product" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "5. " << UI::ICON_SEARCH << " Search Products" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "6. " << UI::ICON_UPDATE << " Restock Product" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "7. " << UI::ICON_UPDATE << " Adjust Stock" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "8. " << UI::ICON_ALERTS << " View Low Stock Products" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. " << UI::ICON_LOGOUT << " Back to Main Menu" << UI::COLOR_RESET << std::endl;
        UI::printLine('=', 60);
        std::cout << std::endl;  // Add spacing before prompt
        
        int choice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 8);
        if (checkTimeout(choice)) return;
        
        switch (choice) {
            case 0:
                return;
                
            case 1: {
                UI::printInfo("Loading products...");
                auto products = invManager.getAllProducts();
                invManager.displayProducts(products);
                Utils::pause();
                break;
            }
            
            case 2: {
                UI::printSectionTitle("=== Add New Product ===");
                UI::printInfo("Enter 0 at any prompt to cancel");
                
                // Show available categories first
                invManager.displayCategories();
                std::cout << std::endl;
                
                // Step 1: Get and validate barcode
                std::string barcode;
                while (true) {
                    barcode = getInput("Barcode (or 0 to cancel): ");
                    if (barcode == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    if (!Utils::isValidBarcode(barcode)) {
                        UI::printError("Invalid barcode format. Please try again.");
                        UI::printTip("Barcode must be 8-20 alphanumeric characters");
                        continue;  // Stay on barcode field
                    }
                    
                    break;  // Valid, proceed to name
                }
                
                if (barcode == "0") break;
                
                // Step 2: Get and validate name
                std::string name;
                while (true) {
                    name = getInput("Product Name (or 0 to cancel): ");
                    if (name == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    if (name.empty() || name.length() > 200) {
                        UI::printError("Product name must be 1-200 characters. Please try again.");
                        continue;  // Stay on name field
                    }
                    
                    break;  // Valid, proceed to description
                }
                
                if (name == "0") break;
                
                // Step 3: Get description (no validation)
                std::string description = getInput("Description: ");
                
                // Step 4: Get and validate category ID
                int categoryId;
                while (true) {
                    categoryId = getIntInput("Category ID (or 0 to cancel): ", 0);
                    if (categoryId == 0) {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    if (categoryId <= 0) {
                        UI::printError("Invalid category ID. Please try again.");
                        continue;  // Stay on category field
                    }
                    
                    break;  // Valid, proceed to price
                }
                
                if (categoryId == 0) break;
                
                // Step 5: Get and validate price
                double price;
                while (true) {
                    price = getDoubleInput("Price: ");
                    
                    if (price <= 0.0 || price > 999999.99) {
                        UI::printError("Price must be between 0.01 and 999999.99. Please try again.");
                        continue;  // Stay on price field
                    }
                    
                    break;  // Valid, proceed to cost
                }
                
                // Step 6: Get and validate cost
                double cost;
                while (true) {
                    cost = getDoubleInput("Cost: ");
                    
                    if (cost < 0.0 || cost > price) {
                        UI::printError("Cost cannot be negative or greater than price. Please try again.");
                        continue;  // Stay on cost field
                    }
                    
                    break;  // Valid, proceed to stock
                }
                
                // Step 7: Get and validate stock
                int stock;
                while (true) {
                    stock = getIntInput("Initial Stock: ", 0);
                    
                    if (stock < 0) {
                        UI::printError("Initial stock cannot be negative. Please try again.");
                        continue;  // Stay on stock field
                    }
                    
                    break;  // Valid, proceed to reorder level
                }
                
                // Step 8: Get and validate reorder level
                int reorderLevel;
                while (true) {
                    reorderLevel = getIntInput("Reorder Level: ", 0);
                    
                    if (reorderLevel < 0) {
                        UI::printError("Reorder level cannot be negative. Please try again.");
                        continue;  // Stay on reorder level field
                    }
                    
                    break;  // Valid, proceed to supplier
                }
                
                // Step 9: Select supplier
                std::string supplier = selectSupplier();
                if (supplier == "0") {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Step 10: Attempt to add product
                if (invManager.addProduct(barcode, name, description, categoryId,
                                         price, cost, stock, reorderLevel, supplier)) {
                    Utils::pause();
                }
                break;
            }
            
            case 3: {
                // Display all products first
                UI::printInfo("Loading products...");
                auto products = invManager.getAllProducts();
                invManager.displayProducts(products);
                std::cout << "\n";
                
                // Show products table first
                Utils::clearScreen();
                UI::printHeader("AVAILABLE PRODUCTS", 60);
                invManager.displayProducts(products);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Update Product ===");
                UI::printInfo("Enter 0 to cancel");
                int productId = getIntInput("Enter Product ID to update: ", 0);
                if (productId == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Validate product exists
                bool productExists = false;
                for (const auto& prod : products) {
                    if (prod->getProductId() == productId) {
                        productExists = true;
                        break;
                    }
                }
                
                if (!productExists) {
                    UI::printError("Product ID not found. Please enter a valid Product ID from the list above.");
                    Utils::pause();
                    break;
                }
                
                // Show available categories before starting input loop
                invManager.displayCategories();
                std::cout << std::endl;
                
                // Step 1: Get and validate name
                std::string name;
                while (true) {
                    name = getInput("Product Name (or 0 to cancel): ");
                    if (name == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    if (name.empty() || name.length() > 200) {
                        UI::printError("Product name must be 1-200 characters. Please try again.");
                        continue;  // Stay on name field
                    }
                    
                    break;  // Valid, proceed to description
                }
                
                if (name == "0") break;
                
                // Step 2: Get description (no validation)
                std::string description = getInput("Description: ");
                
                // Step 3: Get and validate category ID
                int categoryId;
                while (true) {
                    categoryId = getIntInput("Category ID (or 0 to cancel): ", 0);
                    if (categoryId == 0) {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    if (categoryId <= 0) {
                        UI::printError("Invalid category ID. Please try again.");
                        continue;  // Stay on category field
                    }
                    
                    break;  // Valid, proceed to price
                }
                
                if (categoryId == 0) break;
                
                // Step 4: Get and validate price
                double price;
                while (true) {
                    price = getDoubleInput("Price: ");
                    
                    if (price < BusinessConstants::MIN_PRODUCT_PRICE || price > BusinessConstants::MAX_PRODUCT_PRICE) {
                        UI::printError("Price must be between " + Utils::formatCurrency(BusinessConstants::MIN_PRODUCT_PRICE) + 
                                     " and " + Utils::formatCurrency(BusinessConstants::MAX_PRODUCT_PRICE) + ". Please try again.");
                        continue;  // Stay on price field
                    }
                    
                    break;  // Valid, proceed to cost
                }
                
                // Step 5: Get and validate cost
                double cost;
                while (true) {
                    cost = getDoubleInput("Cost: ");
                    
                    if (cost < 0.0 || cost > price) {
                        UI::printError("Cost cannot be negative or greater than price. Please try again.");
                        continue;  // Stay on cost field
                    }
                    
                    break;  // Valid, proceed to reorder level
                }
                
                // Step 6: Get and validate reorder level
                int reorderLevel;
                while (true) {
                    reorderLevel = getIntInput("Reorder Level: ", 0);
                    
                    if (reorderLevel < 0) {
                        UI::printError("Reorder level cannot be negative. Please try again.");
                        continue;  // Stay on reorder level field
                    }
                    
                    break;  // Valid, proceed to supplier
                }
                
                // Step 7: Select supplier
                std::string supplier = selectSupplier();
                if (supplier == "0") {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Step 8: Attempt to update product
                if (invManager.updateProduct(productId, name, description, categoryId,
                                            price, cost, reorderLevel, supplier)) {
                    Utils::pause();
                }
                break;
            }
            
            case 4: {
                // DELETE PRODUCT
                UI::printSectionTitle("=== All Products ===");
                UI::printInfo("Loading products...");
                auto products = invManager.getAllProducts();
                invManager.displayProducts(products);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Delete Product ===");
                int idSelection = getIntInput("Enter Product ID to delete (1-" + std::to_string(products.size()) + ") or 0 to cancel: ", 0, static_cast<int>(products.size()));
                if (idSelection == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Validate ID selection
                if (idSelection < 1 || idSelection > static_cast<int>(products.size())) {
                    UI::printError("Invalid ID!");
                    Utils::pause();
                    break;
                }
                
                // Map display ID to actual database ID
                int actualProductId = products[static_cast<size_t>(idSelection) - 1]->getProductId();
                std::string productName = products[static_cast<size_t>(idSelection) - 1]->getProductName();
                
                // Show which product is being deleted
                UI::printInfo("Selected: Product #" + std::to_string(idSelection) + " - " + productName);
                std::cout << "\n";
                
                // Confirmation for delete
                UI::printLine('=', 80);
                UI::printCentered("⚠️  DELETE PRODUCT WARNING  ⚠️", UI::COLOR_BRIGHT_RED + UI::COLOR_BOLD);
                UI::printLine('=', 80);
                UI::printError("This will permanently delete this product:");
                UI::printError("  • Product information");
                UI::printError("  • Stock records");
                UI::printError("  • Transaction history");
                std::cout << "\n";
                
                std::string confirm = getInput("Type 'DELETE' to confirm (or anything else to cancel): ");
                
                if (confirm == "DELETE") {
                    UI::printInfo("Processing deletion...");
                    if (invManager.deleteProduct(actualProductId)) {
                        UI::printSuccess("Product permanently deleted from system.");
                    } else {
                        UI::printError("Failed to delete product.");
                    }
                } else {
                    UI::printInfo("Delete operation cancelled. No changes made.");
                }
                Utils::pause();
                break;
            }
            
            case 5: {
                // SEARCH PRODUCTS
                UI::printSectionTitle("=== All Products ===");
                UI::printInfo("Loading products...");
                auto allProducts = invManager.getAllProducts();
                invManager.displayProducts(allProducts);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Search Products ===");
                UI::printInfo("Search by name or barcode");
                UI::printInfo("Enter search term to filter the list above, or press Enter to see all");
                std::string searchTerm = getInput("Search (name or barcode, or press Enter for all): ");
                
                if (searchTerm.empty()) {
                    // Show all products if no search term
                    UI::printInfo("Showing all products:");
                    invManager.displayProducts(allProducts);
                } else {
                    auto products = invManager.searchProducts(searchTerm);
                    if (products.empty()) {
                        UI::printWarning("No products found matching: " + searchTerm);
                    } else {
                        UI::printSuccess("Found " + std::to_string(products.size()) + " product(s) matching: " + searchTerm);
                        invManager.displayProducts(products);
                    }
                }
                Utils::pause();
                break;
            }
            
            case 6: {
                // RESTOCK PRODUCT
                // Display all products first
                UI::printInfo("Loading products...");
                auto products = invManager.getAllProducts();
                invManager.displayProducts(products);
                std::cout << "\n";
                
                UI::printInfo("Enter row number (1-" + std::to_string(products.size()) + ") or 0 to cancel");
                int rowSelection = getIntInput("Enter Row Number: ", 0, static_cast<int>(products.size()));
                if (rowSelection == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Map row number to actual database ID
                if (rowSelection < 1 || rowSelection > static_cast<int>(products.size())) {
                    UI::printError("Invalid row number!");
                    Utils::pause();
                    break;
                }
                
                int actualProductId = products[static_cast<size_t>(rowSelection) - 1]->getProductId();
                
                bool success = false;
                while (!success) {
                    int quantity = getIntInput("Quantity to add: ", 1);
                    if (quantity <= 0) {
                        UI::printError("Quantity must be greater than 0. Please try again.");
                        continue;
                    }
                    
                    std::string notes = getInput("Notes: ");
                    
                    // Attempt to restock - loop continues if it fails
                    success = invManager.restockProduct(actualProductId, quantity, notes);
                    if (!success) {
                        UI::printWarning("Please correct the errors above and try again.");
                        std::cout << std::endl;
                    }
                }
                
                if (success) {
                    Utils::pause();
                }
                break;
            }
            
            case 7: {
                // ADJUST STOCK
                // Display all products first
                UI::printInfo("Loading products...");
                auto products = invManager.getAllProducts();
                invManager.displayProducts(products);
                std::cout << "\n";
                
                UI::printInfo("Enter row number (1-" + std::to_string(products.size()) + ") or 0 to cancel");
                int rowSelection = getIntInput("Enter Row Number: ", 0, static_cast<int>(products.size()));
                if (rowSelection == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Map row number to actual database ID
                if (rowSelection < 1 || rowSelection > static_cast<int>(products.size())) {
                    UI::printError("Invalid row number!");
                    Utils::pause();
                    break;
                }
                
                int actualProductId = products[static_cast<size_t>(rowSelection) - 1]->getProductId();
                
                bool success = false;
                while (!success) {
                    int newQuantity = getIntInput("New Stock Quantity: ", 0);
                    if (newQuantity < 0) {
                        UI::printError("Stock quantity cannot be negative. Please try again.");
                        continue;
                    }
                    
                    std::string notes = getInput("Notes: ");
                    
                    // Attempt to adjust stock - loop continues if it fails
                    success = invManager.adjustStock(actualProductId, newQuantity, notes);
                    if (!success) {
                        UI::printWarning("Please correct the errors above and try again.");
                        std::cout << std::endl;
                    }
                }
                
                if (success) {
                    Utils::pause();
                }
                break;
            }
            
            case 8: {
                auto products = invManager.getLowStockProducts();
                invManager.displayProducts(products);
                Utils::pause();
                break;
            }
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error in inventory management: " << e.what() << std::endl;
        Utils::pause();
    } catch (...) {
        std::cerr << "Unknown error in inventory management" << std::endl;
        Utils::pause();
    }
}

void MenuHandlers::handleCustomerManagement(CustomerManager& customerManager, AuthManager* authManager) {
    try {
        Utils::clearScreen();
        UI::printHeader("CUSTOMER MANAGEMENT", 60);
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. " << UI::ICON_VIEW << " View All Customers" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. " << UI::ICON_SEARCH << " Search Customer" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. " << UI::ICON_CREATE << " Add New Customer" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. " << UI::ICON_UPDATE << " Update Customer" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "5. " << UI::ICON_DELETE << " Delete Customer" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "6. " << UI::ICON_CLIPBOARD << " View Customer Details & History" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "7. " << UI::ICON_UPDATE << " Add Customer Remark/Note" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "8. " << UI::ICON_VIEW << " View by Segment (VIP, Premium, etc.)" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "9. " << UI::ICON_UPDATE << " Auto-Update All Segments" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "10. " << UI::ICON_CHART << " View Segment Statistics" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "11. " << UI::ICON_ALERTS << " Customers Needing Attention" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. " << UI::ICON_LOGOUT << " Back to Main Menu" << UI::COLOR_RESET << std::endl;
        UI::printLine('=', 60);
        std::cout << std::endl;  // Add spacing before prompt
        
        int choice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 12);
        if (checkTimeout(choice)) return;
        
        switch (choice) {
            case 0:
                return;
                
            case 1: {
                auto customers = customerManager.getAllCustomers();
                customerManager.displayCustomers(customers);
                Utils::pause();
                break;
            }
            
            case 2: {
                // Display all customers first for reference
                UI::printSectionTitle("=== All Customers ===");
                auto allCustomers = customerManager.getAllCustomers();
                customerManager.displayCustomers(allCustomers);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Search Customer ===");
                UI::printInfo("Search by name, email, or phone");
                UI::printInfo("Enter search term to filter the list above, or press Enter to see all");
                std::string searchTerm = getInput("Search (name/email/phone, or press Enter for all): ");
                
                if (searchTerm.empty()) {
                    // Show all customers if no search term
                    UI::printInfo("Showing all customers:");
                    customerManager.displayCustomers(allCustomers);
                } else {
                    auto customers = customerManager.searchCustomers(searchTerm);
                    if (customers.empty()) {
                        UI::printWarning("No customers found matching: " + searchTerm);
                    } else {
                        UI::printSuccess("Found " + std::to_string(customers.size()) + " customer(s) matching: " + searchTerm);
                        customerManager.displayCustomers(customers);
                    }
                }
                Utils::pause();
                break;
            }
            
            case 3: {
                UI::printSectionTitle("=== Add New Customer ===");
                UI::printInfo("Enter 0 to cancel");
                
                // Step 1: Get and validate name
                std::string name;
                while (true) {
                    name = getInput("Full Name (or 0 to cancel): ");
                    if (name == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    if (name.empty() || name.length() > 100) {
                        UI::printError("Name must be 1-100 characters. Please try again.");
                        continue;  // Stay on name field
                    }
                    
                    break;  // Valid, proceed to email
                }
                
                if (name == "0") break;
                
                // Step 2: Get and validate email
                std::string email;
                while (true) {
                    email = getInput("Email (or 0 to cancel): ");
                    if (email == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    if (!Utils::isValidEmail(email)) {
                        UI::printError("Invalid email format. Please try again.");
                        UI::printTip("Example: user@example.com");
                        continue;  // Stay on email field
                    }
                    
                    break;  // Valid, proceed to phone
                }
                
                if (email == "0") break;
                
                // Step 3: Get and validate phone (optional)
                std::string phone;
                while (true) {
                    phone = getInput("Phone (optional, or 0 to cancel): ");
                    if (phone == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    if (!phone.empty() && !Utils::isValidPhoneNumber(phone)) {
                        UI::printError("Invalid phone number format. Please try again.");
                        UI::printTip("Example: +1234567890 or 123-456-7890");
                        continue;  // Stay on phone field
                    }
                    
                    break;  // Valid or empty, proceed to remarks
                }
                
                if (phone == "0") break;
                
                // Step 4: Get remarks (no validation)
                std::string remarks = getInput("Initial Remarks (optional): ");
                
                // Step 5: Attempt to create customer
                if (customerManager.createCustomer(name, email, phone, remarks)) {
                    UI::printInfo("Note: Customer starts as 'New' and will auto-update to VIP/Premium/Regular based on spending!");
                    Utils::pause();
                }
                break;
            }
            
            case 4: {
                // Display all customers first
                auto customers = customerManager.getAllCustomers();
                customerManager.displayCustomers(customers);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Update Customer ===");
                UI::printInfo("Enter 0 to cancel");
                int customerId = getIntInput("Customer ID to update (or 0 to cancel): ", 0);
                if (customerId == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                auto customer = customerManager.getCustomer(customerId);
                if (!customer) {
                    UI::printError("Customer not found!");
                    Utils::pause();
                    break;
                }
                
                std::cout << "\n";
                customer->display();
                std::cout << "\n";
                
                UI::printSectionTitle("=== Update Customer Information ===");
                UI::printInfo("Press Enter to keep current value");
                
                // Step 1: Get and validate name
                std::string name;
                while (true) {
                    name = getInput("Full Name [" + customer->name + "]: ");
                    if (name.empty()) name = customer->name;
                    
                    if (name.length() > 100) {
                        UI::printError("Name must be 1-100 characters. Please try again.");
                        continue;  // Stay on name field
                    }
                    
                    break;  // Valid, proceed to email
                }
                
                // Step 2: Get and validate email
                std::string email;
                while (true) {
                    email = getInput("Email [" + customer->email + "]: ");
                    if (email.empty()) email = customer->email;
                    
                    if (!Utils::isValidEmail(email)) {
                        UI::printError("Invalid email format. Please try again.");
                        UI::printTip("Example: user@example.com");
                        continue;  // Stay on email field
                    }
                    
                    break;  // Valid, proceed to phone
                }
                
                // Step 3: Get and validate phone
                std::string phone;
                while (true) {
                    phone = getInput("Phone [" + customer->phone + "]: ");
                    if (phone.empty()) phone = customer->phone;
                    
                    if (!phone.empty() && !Utils::isValidPhoneNumber(phone)) {
                        UI::printError("Invalid phone number format. Please try again.");
                        UI::printTip("Example: +1234567890 or 123-456-7890");
                        continue;  // Stay on phone field
                    }
                    
                    break;  // Valid, proceed to remarks
                }
                
                // Step 4: Get remarks (no validation)
                std::string remarks = getInput("Remarks [current: " + customer->remarks.substr(0, 30) + "...]: ");
                if (remarks.empty()) remarks = customer->remarks;
                
                // Step 5: Attempt to update customer
                if (customerManager.updateCustomer(customerId, name, email, phone, remarks)) {
                    Utils::pause();
                }
                break;
            }
            
            case 5: {
                // DELETE CUSTOMER
                auto customers = customerManager.getAllCustomers();
                customerManager.displayCustomers(customers);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Delete Customer ===");
                int idSelection = getIntInput("Enter Customer ID to delete (1-" + std::to_string(customers.size()) + ") or 0 to cancel: ", 0, static_cast<int>(customers.size()));
                if (idSelection == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Validate ID selection
                if (idSelection < 1 || idSelection > static_cast<int>(customers.size())) {
                    UI::printError("Invalid ID!");
                    Utils::pause();
                    break;
                }
                
                // Map display ID to actual database ID
                int actualCustomerId = customers[static_cast<size_t>(idSelection) - 1].customerId;
                std::string customerName = customers[static_cast<size_t>(idSelection) - 1].name;
                
                // Show which customer is being deleted
                UI::printInfo("Selected: Customer #" + std::to_string(idSelection) + " - " + customerName);
                std::cout << "\n";
                
                // Confirmation for delete
                UI::printLine('=', 80);
                UI::printCentered("⚠️  DELETE CUSTOMER WARNING  ⚠️", UI::COLOR_BRIGHT_RED + UI::COLOR_BOLD);
                UI::printLine('=', 80);
                UI::printError("This will permanently delete this customer and all related data:");
                UI::printError("  • Customer profile");
                UI::printError("  • Purchase history");
                UI::printError("  • Loyalty points");
                std::cout << "\n";
                
                std::string confirm = getInput("Type 'DELETE' to confirm (or anything else to cancel): ");
                
                if (confirm == "DELETE") {
                    UI::printInfo("Processing deletion...");
                    if (customerManager.deleteCustomer(actualCustomerId)) {
                        UI::printSuccess("Customer permanently deleted from system.");
                    } else {
                        UI::printError("Failed to delete customer.");
                    }
                } else {
                    UI::printInfo("Delete operation cancelled. No changes made.");
                }
                Utils::pause();
                break;
            }
            
            case 6: {
                // VIEW CUSTOMER DETAILS
                auto customers = customerManager.getAllCustomers();
                customerManager.displayCustomers(customers);
                std::cout << "\n";
                
                UI::printSectionTitle("=== View Customer Details & History ===");
                int idSelection = getIntInput("Enter Customer ID (1-" + std::to_string(customers.size()) + ") or 0 to cancel: ", 0, static_cast<int>(customers.size()));
                if (idSelection == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Validate ID selection
                if (idSelection < 1 || idSelection > static_cast<int>(customers.size())) {
                    UI::printError("Invalid ID!");
                    Utils::pause();
                    break;
                }
                
                int actualCustomerId = customers[static_cast<size_t>(idSelection) - 1].customerId;
                customerManager.viewCustomerPurchaseHistory(actualCustomerId);
                Utils::pause();
                break;
            }
            
            case 7: {
                // Display all customers first
                auto customers = customerManager.getAllCustomers();
                customerManager.displayCustomers(customers);
                std::cout << "\n";
                
                UI::printSectionTitle("=== Add Customer Remark/Note ===");
                UI::printInfo("Enter 0 to cancel");
                int customerId = getIntInput("Customer ID: ", 0);
                if (customerId == 0) {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                auto customer = customerManager.getCustomer(customerId);
                if (!customer) {
                    UI::printError("Customer not found!");
                    Utils::pause();
                    break;
                }
                
                std::cout << "\n";
                customer->display();
                std::cout << "\n";
                
                std::string remark = getInput("Enter new remark/note: ");
                if (!remark.empty()) {
                    customerManager.addCustomerRemark(customerId, remark);
                    UI::printSuccess("Remark added! This will be saved with timestamp.");
                }
                Utils::pause();
                break;
            }
            
            case 8: {
                UI::printSectionTitle("=== Select Segment ===");
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. VIP (Top customers $20,000+)" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. Premium (Good customers $5,000+)" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. Regular (Standard customers $500+)" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. New (First-time buyers)" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "5. At-Risk (Inactive 90+ days)" << UI::COLOR_RESET << std::endl;
                
                int segChoice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 1, 5);
                
                CustomerSegment seg;
                switch(segChoice) {
                    case 1: seg = CustomerSegment::VIP; break;
                    case 2: seg = CustomerSegment::PREMIUM; break;
                    case 3: seg = CustomerSegment::REGULAR; break;
                    case 4: seg = CustomerSegment::NEW; break;
                    case 5: seg = CustomerSegment::AT_RISK; break;
                    default: seg = CustomerSegment::NEW; break;
                }
                
                auto customers = customerManager.getCustomersBySegment(seg);
                customerManager.displayCustomers(customers);
                Utils::pause();
                break;
            }
            
            case 9: {
                UI::printSectionTitle("=== Auto-Update All Customer Segments ===");
                UI::printInfo("This will automatically update customer segments based on:");
                std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_CYAN << "  - VIP: $20,000+ total spending" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_CYAN << "  - Premium: $5,000-$19,999 spending" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_CYAN << "  - Regular: $500-$4,999 spending" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_CYAN << "  - At-Risk: No purchase in 90+ days" << UI::COLOR_RESET << std::endl;
                UI::printInfo("Remarks will be auto-generated for each customer.");
                
                std::string confirm = getInput("Proceed? (yes/no): ");
                if (confirm == "yes" || confirm == "y" || confirm == "YES") {
                    int updated = customerManager.autoUpdateAllSegments();
                    UI::printSuccess("Done! " + std::to_string(updated) + " customers updated.");
                } else {
                    UI::printInfo("Cancelled.");
                }
                Utils::pause();
                break;
            }
            
            case 10: {
                customerManager.displaySegmentStatistics();
                Utils::pause();
                break;
            }
            
            case 11: {
                UI::printSectionTitle("=== Customers Needing Attention ===");
                UI::printInfo("Showing At-Risk customers and New customers without 2nd purchase:");
                std::cout << "\n";
                auto customers = customerManager.getCustomersNeedingAttention();
                customerManager.displayCustomers(customers);
                
                if (!customers.empty()) {
                    std::cout << "\n";
                    UI::printInfo("Recommended Actions:");
                    std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_YELLOW << "  - At-Risk customers: Send win-back offer" << UI::COLOR_RESET << std::endl;
                    std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_YELLOW << "  - New customers: Send 2nd purchase coupon" << UI::COLOR_RESET << std::endl;
                }
                Utils::pause();
                break;
            }
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error in customer management: " << e.what() << std::endl;
        Utils::pause();
    } catch (...) {
        std::cerr << "Unknown error in customer management" << std::endl;
        Utils::pause();
    }
}

void MenuHandlers::handleCouponManagement(SalesModule& salesModule, User* currentUser) {
    CouponManager couponManager(currentUser);
    bool continueCouponMenu = true;
    
    while (continueCouponMenu) {
        try {
            Utils::clearScreen();
            UI::printHeader("COUPON MANAGEMENT", 60);
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. " << UI::ICON_CREATE << " Create New Coupon" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. " << UI::ICON_VIEW << " View All Coupons" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. " << UI::ICON_VIEW << " View Active Coupons" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. " << UI::ICON_UPDATE << " Apply Coupon to Cart" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. " << UI::ICON_LOGOUT << " Back to Sales Menu" << UI::COLOR_RESET << std::endl;
            UI::printLine('=', 60);
            std::cout << std::endl;
            
            int choice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 4);
            if (checkTimeout(choice)) return;
            
            switch (choice) {
                case 0:
                    continueCouponMenu = false;
                    break;
                    
                case 1: {
                    Utils::clearScreen();
                    UI::printHeader("CREATE NEW COUPON", 60);
                    UI::printInfo("Enter coupon details. Enter 0 to cancel.");
                    std::cout << std::endl;
                    
                    std::string couponCode = getInput("Coupon Code (3-20 alphanumeric): ");
                    if (couponCode == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    std::string description = getInput("Description: ");
                    if (description == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    std::cout << "\nDiscount Type:" << std::endl;
                    std::cout << "1. Percentage" << std::endl;
                    std::cout << "2. Fixed Amount" << std::endl;
                    int discountTypeChoice = getIntInput("Select type (1 or 2): ", 1, 2);
                    std::string discountType = (discountTypeChoice == 1) ? "PERCENTAGE" : "FIXED";
                    
                    double discountValue = getDoubleInput("Discount Value: ");
                    if (discountValue <= 0) {
                        UI::printError("Discount value must be greater than 0.");
                        Utils::pause();
                        break;
                    }
                    
                    if (discountType == "PERCENTAGE" && discountValue > 100) {
                        UI::printError("Percentage discount cannot exceed 100%.");
                        Utils::pause();
                        break;
                    }
                    
                    double minPurchase = getDoubleInput("Minimum Purchase Amount (0 for no minimum): ", 0.0);
                    double maxDiscount = 0.0;
                    if (discountType == "PERCENTAGE") {
                        maxDiscount = getDoubleInput("Maximum Discount Amount (0 for unlimited): ", 0.0);
                    }
                    
                    std::string validFrom = getInput("Valid From (YYYY-MM-DD): ");
                    if (validFrom == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    std::string validUntil = getInput("Valid Until (YYYY-MM-DD): ");
                    if (validUntil == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    int usageLimit = getIntInput("Usage Limit (0 for unlimited): ", 0);
                    
                    bool success = couponManager.createCoupon(
                        couponCode, description, discountType, discountValue,
                        minPurchase, maxDiscount, validFrom, validUntil, usageLimit
                    );
                    
                    if (success) {
                        UI::printSuccess("Coupon created successfully!");
                    }
                    Utils::pause();
                    break;
                }
                
                case 2: {
                    Utils::clearScreen();
                    couponManager.viewCoupons();
                    Utils::pause();
                    break;
                }
                
                case 3: {
                    Utils::clearScreen();
                    couponManager.viewActiveCoupons();
                    Utils::pause();
                    break;
                }
                
                case 4: {
                    Utils::clearScreen();
                    UI::printSectionTitle("=== Apply Coupon/Voucher ===");
                    UI::printInfo("Enter 0 to cancel");
                    
                    // Show available coupons first
                    salesModule.displayAvailableCoupons();
                    std::cout << std::endl;
                    
                    std::string couponCode = getInput("Coupon Code (or 0 to cancel): ");
                    if (couponCode == "0") {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    salesModule.applyCoupon(couponCode);
                    salesModule.displayCart();
                    Utils::pause();
                    break;
                }
                
                default:
                    UI::printError("Invalid choice. Please try again.");
                    Utils::pause();
                    break;
            }
        } catch (const std::exception& e) {
            std::cerr << "Error in coupon management: " << e.what() << std::endl;
            Utils::pause();
        } catch (...) {
            std::cerr << "Unknown error in coupon management" << std::endl;
            Utils::pause();
        }
    }
}

void MenuHandlers::handleSalesProcessing(SalesModule& salesModule, User* currentUser, AuthManager* authManager) {
    // Loop to keep user in sales processing until they choose to exit
    bool continueSales = true;
    
    while (continueSales) {
        try {
            Utils::clearScreen();
            UI::printHeader("SALES PROCESSING", 60);
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. " << UI::ICON_CREATE << " Add Item to Cart (by Barcode)" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. " << UI::ICON_CREATE << " Add Item to Cart (by ID)" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. " << UI::ICON_VIEW << " View Cart" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. " << UI::ICON_DELETE << " Remove Item from Cart" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "5. " << UI::ICON_UPDATE << " Update Item Quantity" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "6. " << UI::ICON_UPDATE << " Apply Percentage Discount" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "7. " << UI::ICON_UPDATE << " Apply Fixed Discount" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "8. " << UI::ICON_UPDATE << " Coupon Management" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "9. " << UI::ICON_SALES << " Checkout" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "10. " << UI::ICON_DELETE << " Clear Cart" << UI::COLOR_RESET << std::endl;
            std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. " << UI::ICON_LOGOUT << " Back to Main Menu" << UI::COLOR_RESET << std::endl;
            UI::printLine('=', 60);
            std::cout << std::endl;  // Add spacing before prompt
            
            int choice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 11);
            if (checkTimeout(choice)) return;
            
            switch (choice) {
                case 0:
                    continueSales = false;
                    break;
                
            case 1: {
                // Show products table first for reference (barcode lookup)
                Utils::clearScreen();
                UI::printHeader("AVAILABLE PRODUCTS", 60);
                UI::printInfo("Loading products...");
                InventoryManager invManager(currentUser);
                auto products = invManager.getAllProducts();
                invManager.displayProducts(products);
                std::cout << "\n";
                
                UI::printInfo("Scan barcode or enter barcode from the list above");
                std::string barcode = getInput("Scan/Enter Barcode: ");
                if (barcode == "0") {
                    UI::printInfo("Operation cancelled.");
                    Utils::pause();
                    break;
                }
                
                int quantity = getIntInput("Quantity: ", 1, 10000);
                if (quantity <= 0) {
                    UI::printError("Quantity must be greater than 0.");
                    Utils::pause();
                    break;
                }
                
                if (!salesModule.addToCart(barcode, quantity)) {
                    UI::printError("Failed to add product to cart. Please check barcode and stock availability.");
                }
                Utils::pause();
                break;
            }
            
            case 2: {
                // IMPROVED UX: Show products first before asking for ID
                Utils::clearScreen();
                UI::printHeader("BROWSE PRODUCTS", 60);
                UI::printInfo("Loading products...");
                InventoryManager invManager(currentUser);
                auto products = invManager.getAllProducts();
                invManager.displayProducts(products);
                
                UI::printInfo("Enter Product ID from the list above");
                bool validProduct = false;
                while (!validProduct) {
                    int productId = getIntInput("Product ID (or 0 to cancel): ", 0);
                    
                    if (productId == 0) {
                        UI::printInfo("Operation cancelled.");
                        Utils::pause();
                        break;
                    }
                    
                    // Validate product exists
                    bool productExists = false;
                    for (const auto& prod : products) {
                        if (prod->getProductId() == productId) {
                            productExists = true;
                            break;
                        }
                    }
                    
                    if (!productExists) {
                        UI::printError("Product ID not found. Please enter a valid Product ID from the list above.");
                        continue;
                    }
                    
                    int quantity = getIntInput("Quantity: ", 1, 10000);
                    if (quantity <= 0) {
                        UI::printError("Quantity must be greater than 0. Please try again.");
                        continue;
                    }
                    
                    validProduct = true;
                    if (!salesModule.addToCartById(productId, quantity)) {
                        UI::printError("Failed to add product to cart. Please check stock availability.");
                        validProduct = false;
                        continue;
                    }
                    Utils::pause();
                }
                break;
            }
            
            case 3:
                salesModule.displayCart();
                Utils::pause();
                break;
                
            case 4: {
                salesModule.displayCart();
                int index = getIntInput("Item number to remove: ", 1) - 1;
                salesModule.removeFromCart(index);
                Utils::pause();
                break;
            }
            
            case 5: {
                salesModule.displayCart();
                int index = getIntInput("Item number: ", 1) - 1;
                int quantity = getIntInput("New quantity: ", 0, 10000);
                salesModule.updateCartItemQuantity(index, quantity);
                Utils::pause();
                break;
            }
            
            case 6: {
                double percentage = getDoubleInput("Discount Percentage: ", BusinessConstants::MIN_PERCENTAGE, BusinessConstants::MAX_PERCENTAGE);
                salesModule.applyPercentageDiscount(percentage);
                salesModule.displayCart();
                Utils::pause();
                break;
            }
            
            case 7: {
                double amount = getDoubleInput("Discount Amount: ");
                salesModule.applyFixedDiscount(amount);
                salesModule.displayCart();
                Utils::pause();
                break;
            }
            
            case 8: {
                handleCouponManagement(salesModule, currentUser);
                break;
            }
            
            case 9: {
                salesModule.displayCart();
                
                if (salesModule.getTotal() <= 0) {
                    UI::printError("Cart is empty or invalid");
                    Utils::pause();
                    break;
                }
                
                // CUSTOMER SELECTION - Centered layout (matches system design)
                std::cout << "\n";
                UI::printLine('=', 80);
                UI::printCentered("SELECT CUSTOMER", UI::COLOR_BRIGHT_CYAN + UI::COLOR_BOLD);
                UI::printLine('=', 80);
                UI::printCentered("[*] TIP: Link customers to track loyalty points!", UI::COLOR_BRIGHT_YELLOW);
                UI::printLine('=', 80);
                std::cout << "\n";
                
                std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_GREEN << "1. Existing Customer (Browse & Select)" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(33) << "- Earn loyalty points" << std::endl;
                std::cout << UI::getLeftPadding(33) << "- Track purchase history" << std::endl;
                std::cout << std::endl;
                
                std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_GREEN << "2. New Customer (Quick Add)" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(33) << "- Create customer account" << std::endl;
                std::cout << UI::getLeftPadding(33) << "- Start earning points immediately" << std::endl;
                std::cout << std::endl;
                
                std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_GREEN << "3. Walk-in Member (Quick Register)" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(33) << "- Customer wants loyalty points" << std::endl;
                std::cout << UI::getLeftPadding(33) << "- Capture basic info (name, phone, email)" << std::endl;
                std::cout << UI::getLeftPadding(33) << "- Earn points from this purchase" << std::endl;
                std::cout << std::endl;
                
                std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_GREEN << "4. Walk-in Guest (Anonymous)" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(33) << "- No customer record needed" << std::endl;
                std::cout << UI::getLeftPadding(33) << "- No points earned" << std::endl;
                std::cout << UI::getLeftPadding(33) << "- Faster checkout" << std::endl;
                std::cout << "\n";
                UI::printLine('=', 80);
                
                int customerChoice = getIntInput("Select option: ", 1, 4);
                if (checkTimeout(customerChoice)) return;
                int customerId = 0;  // 0 for walk-in guest
                
                if (customerChoice == 1) {
                    // EXISTING CUSTOMER - ALWAYS SHOW LIST FIRST
                    Utils::clearScreen();
                    UI::printHeader("CUSTOMER LIST", 60);
                    CustomerManager tempCM(currentUser);
                    auto customers = tempCM.getAllCustomers();
                    tempCM.displayCustomers(customers);
                    
                    UI::printInfo("Select customer from list above");
                    UI::printInfo("Or enter 0 to cancel and use walk-in");
                    int rowSelection = getIntInput("Enter Customer ID: ", 0, static_cast<int>(customers.size()));
                    
                    if (rowSelection > 0) {
                        // Map display ID (row number) to actual database ID
                        if (rowSelection > 0 && rowSelection <= static_cast<int>(customers.size())) {
                            customerId = customers[static_cast<size_t>(rowSelection) - 1].customerId;
                            std::string customerName = customers[static_cast<size_t>(rowSelection) - 1].name;
                            UI::printSuccess("Customer selected: " + customerName);
                        } else {
                            UI::printError("Invalid selection. Using walk-in instead.");
                            customerId = 0;
                        }
                    }
                    
                } else if (customerChoice == 2) {
                    // NEW CUSTOMER (Quick Add)
                    std::cout << "\n";
                    UI::printLine('-', 80);
                    UI::printCentered("QUICK ADD NEW CUSTOMER", UI::COLOR_BRIGHT_CYAN + UI::COLOR_BOLD);
                    UI::printLine('-', 80);
                    std::cout << "\n";
                    
                    std::string name = getInput("Customer Name: ");
                    
                    // Validate phone number with retry
                    std::string phone;
                    bool validPhone = false;
                    while (!validPhone) {
                        phone = getInput("Phone Number: ");
                        if (phone.empty() || Utils::isValidPhoneNumber(phone)) {
                            validPhone = true;
                        } else {
                            UI::printError("Invalid phone number format! Must be 10-15 digits.");
                            UI::printTip("Example: 0123456789 or +60123456789");
                            std::string retry = getInput("Try again? (y/n): ");
                            if (Utils::toLowerCase(retry) != "y" && Utils::toLowerCase(retry) != "yes") {
                                UI::printWarning("Registration cancelled. Proceeding as walk-in guest.");
                                customerId = 0;
                                validPhone = true;
                                break;
                            }
                        }
                    }
                    
                    std::string email = getInput("Email (optional, press Enter to skip): ");
                    
                    if (customerId == 0) {
                        // User cancelled phone validation
                    } else {
                        // Generate unique email if not provided
                        std::string finalEmail = email;
                        if (email.empty()) {
                            std::time_t now = std::time(nullptr);
                            finalEmail = "quick_" + std::to_string(now) + "@guest.com";
                        }
                        
                        CustomerManager tempCM(currentUser);
                        if (tempCM.createCustomer(name, finalEmail, phone, "Quick add")) {
                            auto customers = tempCM.searchCustomers(finalEmail.empty() ? name : finalEmail);
                            if (!customers.empty()) {
                                customerId = customers[0].getCustomerId();
                                UI::printSuccess("New customer added successfully! ID: " + std::to_string(customerId));
                                UI::printSuccess("Customer will earn loyalty points from this purchase!");
                            } else {
                                customerId = 0;
                            }
                        } else {
                            UI::printError("Failed to add customer. Proceeding as walk-in guest.");
                            customerId = 0;
                        }
                    }
                    
                } else if (customerChoice == 3) {
                    // WALK-IN MEMBER (Quick Register)
                    std::cout << "\n";
                    UI::printLine('-', 80);
                    UI::printCentered("WALK-IN MEMBER REGISTRATION", UI::COLOR_BRIGHT_CYAN + UI::COLOR_BOLD);
                    UI::printLine('-', 80);
                    UI::printCentered("Capture customer info to track loyalty points", UI::COLOR_BRIGHT_YELLOW);
                    std::cout << "\n";
                    
                    std::string name = getInput("Customer Name: ");
                    if (name.empty()) {
                        UI::printError("Name is required. Proceeding as walk-in guest.");
                        customerId = 0;
                    } else {
                        // Validate phone number with retry
                        std::string phone;
                        bool validPhone = false;
                        while (!validPhone) {
                            phone = getInput("Phone Number: ");
                            if (phone.empty() || Utils::isValidPhoneNumber(phone)) {
                                validPhone = true;
                            } else {
                                UI::printError("Invalid phone number format! Must be 10-15 digits.");
                                UI::printTip("Example: 0123456789 or +60123456789");
                                // Ask if user wants to retry or cancel
                                std::string retry = getInput("Try again? (y/n): ");
                                if (Utils::toLowerCase(retry) != "y" && Utils::toLowerCase(retry) != "yes") {
                                    UI::printWarning("Registration cancelled. Proceeding as walk-in guest.");
                                    customerId = 0;
                                    validPhone = true; // Exit loop
                                    break;
                                }
                            }
                        }
                        
                        if (customerId == 0) {
                            // User cancelled, skip email
                        } else {
                            std::string email = getInput("Email (optional, press Enter to skip): ");
                        
                        // Generate unique email if not provided
                        std::string finalEmail = email;
                        if (email.empty()) {
                            // Generate unique email using timestamp
                            std::time_t now = std::time(nullptr);
                            finalEmail = "walkin_" + std::to_string(now) + "@guest.com";
                        }
                        
                            CustomerManager tempCM(currentUser);
                            if (tempCM.createCustomer(name, finalEmail, phone, "Walk-in member")) {
                            // Get the customer ID after creation
                            auto customers = tempCM.searchCustomers(finalEmail.empty() ? name : finalEmail);
                            if (!customers.empty()) {
                                customerId = customers[0].getCustomerId();  // customers[0] is Customer object, not pointer
                                std::cout << "\nWalk-in member registered successfully! ID: " << customerId << std::endl;
                                UI::printSuccess("Customer will earn loyalty points from this purchase!");
                                UI::printSuccess("They can return and provide ID: " + std::to_string(customerId) + " for future purchases");
                            } else {
                                    customerId = 0;
                                }
                            } else {
                                UI::printError("Failed to register walk-in member. Proceeding as guest.");
                                customerId = 0;
                            }
                        }
                    }
                    
                } else {
                    // WALK-IN GUEST (Anonymous)
                    std::cout << "\n";
                    UI::printLine('-', 80);
                    UI::printCentered("WALK-IN GUEST (ANONYMOUS)", UI::COLOR_BRIGHT_CYAN + UI::COLOR_BOLD);
                    UI::printLine('-', 80);
                    customerId = 0;
                    UI::printCentered("Proceeding without customer record", UI::COLOR_BRIGHT_GREEN);
                    UI::printCentered("Note: No loyalty points will be accumulated", UI::COLOR_BRIGHT_YELLOW);
                    std::cout << "\n";
                }
                
                // PAYMENT
                std::cout << "\n";
                UI::printLine('=', 80);
                UI::printCentered("PAYMENT METHOD SELECTION", UI::COLOR_BRIGHT_CYAN + UI::COLOR_BOLD);
                UI::printLine('=', 80);
                std::cout << "\n";
                std::cout << UI::getLeftPadding(30) << "1. Cash" << std::endl;
                std::cout << UI::getLeftPadding(30) << "2. Card" << std::endl;
                std::cout << UI::getLeftPadding(30) << "3. Mobile" << std::endl;
                std::cout << UI::getLeftPadding(30) << "4. Bank Transfer" << std::endl;
                std::cout << "\n";
                
                int methodChoice = getIntInput("Select: ", 1, 4);
                if (checkTimeout(methodChoice)) return;
                
                PaymentMethod method;
                
                switch (methodChoice) {
                    case 1: method = PaymentMethod::CASH; break;
                    case 2: method = PaymentMethod::CARD; break;
                    case 3: method = PaymentMethod::MOBILE; break;
                    case 4: method = PaymentMethod::BANK_TRANSFER; break;
                    default: method = PaymentMethod::CASH; break;
                }
                
                // Get sale details for breakdown
                const Sale& currentSale = salesModule.getCurrentSale();
                double subtotal = currentSale.getSubtotal();
                double discount = currentSale.getDiscountAmount();
                double tax = currentSale.getTaxAmount();
                double totalAmount = currentSale.getTotalAmount();
                
                // Display payment breakdown
                std::cout << "\n";
                UI::printLine('=', 80);
                UI::printCentered("PAYMENT SUMMARY", UI::COLOR_BRIGHT_CYAN + UI::COLOR_BOLD);
                UI::printLine('=', 80);
                std::cout << "\n";
                
                // Breakdown with proper alignment
                std::cout << UI::getLeftPadding(35) << std::setw(20) << std::left << "Subtotal:" 
                         << UI::COLOR_BRIGHT_WHITE << std::setw(15) << std::right 
                         << Utils::formatCurrency(subtotal) << UI::COLOR_RESET << std::endl;
                
                if (discount > 0) {
                    std::cout << UI::getLeftPadding(35) << std::setw(20) << std::left << "Discount:" 
                             << UI::COLOR_BRIGHT_GREEN << std::setw(15) << std::right 
                             << "-" + Utils::formatCurrency(discount) << UI::COLOR_RESET << std::endl;
                }
                
                std::cout << UI::getLeftPadding(35) << std::setw(20) << std::left << "Tax:" 
                         << UI::COLOR_BRIGHT_WHITE << std::setw(15) << std::right 
                         << Utils::formatCurrency(tax) << UI::COLOR_RESET << std::endl;
                
                std::cout << UI::getLeftPadding(35) << std::string(35, '-') << std::endl;
                
                std::cout << UI::getLeftPadding(35) << std::setw(20) << std::left << "TOTAL AMOUNT DUE:" 
                         << UI::COLOR_BRIGHT_YELLOW + UI::COLOR_BOLD << std::setw(15) << std::right 
                         << Utils::formatCurrency(totalAmount) << UI::COLOR_RESET << std::endl;
                
                std::cout << "\n";
                UI::printLine('=', 80);
                UI::printCentered("PAYMENT OPTIONS", UI::COLOR_BRIGHT_CYAN + UI::COLOR_BOLD);
                UI::printLine('=', 80);
                std::cout << "\n";
                
                std::cout << UI::getLeftPadding(35) << UI::COLOR_BRIGHT_GREEN << "1. Proceed with Payment (" 
                         << Utils::formatCurrency(totalAmount) << ")" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(35) << UI::COLOR_BRIGHT_RED << "0. Cancel Transaction" 
                         << UI::COLOR_RESET << std::endl;
                std::cout << "\n";
                
                int paymentChoice = getIntInput("Select option (1 or 0): ", 0, 1);
                if (checkTimeout(paymentChoice)) return;
                
                if (paymentChoice == 0) {
                    UI::printWarning("Transaction cancelled.");
                    Utils::pause();
                    break;
                }
                
                // Proceed with payment
                double payment = totalAmount;
                UI::printSuccess("Processing payment of " + Utils::formatCurrency(payment) + "...");
                
                if (salesModule.checkout(customerId, method, payment)) {
                    std::cout << "\n"; UI::printSuccess("Transaction completed successfully!");
                    if (customerId > 0) {
                        UI::printSuccess("Customer totals and segment updated automatically!");
                    }
                }
                
                Utils::pause();
                break;
            }
            
                case 10:
                    salesModule.clearCart();
                    std::cout << "Cart cleared!" << std::endl;
                    Utils::pause();
                    break;
                    
                default:
                    UI::printError("Invalid choice");
                    Utils::pause();
                    break;
            }
            
        } catch (const std::exception& e) {
            std::cerr << "Error in sales processing: " << e.what() << std::endl;
            Utils::pause();
        } catch (...) {
            std::cerr << "Unknown error in sales processing" << std::endl;
            Utils::pause();
        }
    }  // End of while loop
}

void MenuHandlers::handleReporting(ReportingModule& reportingModule, AuthManager* authManager) {
    try {
        Utils::clearScreen();
        UI::printHeader("REPORTING MODULE", 60);
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. " << UI::ICON_CHART << " Sales Summary Report" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. " << UI::ICON_INVENTORY << " Inventory Report" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. " << UI::ICON_ALERTS << " Low Stock Report" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. " << UI::ICON_USERS << " Employee Performance Report" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "5. " << UI::ICON_CHART << " Daily Sales Report" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "6. " << UI::ICON_CHART << " Monthly Sales Report" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "7. " << UI::ICON_PACKAGE << " Product Performance Report" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "8. " << UI::ICON_AI << " Business Analytics Dashboard (AI)" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. " << UI::ICON_LOGOUT << " Back to Main Menu" << UI::COLOR_RESET << std::endl;
        UI::printLine('=', 60);
        std::cout << std::endl;  // Add spacing before prompt
        
        int choice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 8);
        
        switch (choice) {
            case 0:
                return;
                
            case 1: {
                std::string startDate = getInput("Start Date (YYYY-MM-DD): ");
                std::string endDate = getInput("End Date (YYYY-MM-DD): ");
                if (reportingModule.generateSalesSummary(startDate, endDate)) {
                    int exportChoice = MenuHandlers::getExportChoice();
                    if (exportChoice == 1) {
                        std::string query = "SELECT DATE(created_at) as sale_date, COUNT(*) as total_sales, "
                                          "SUM(total_amount) as total_revenue, SUM(discount_amount) as total_discounts, "
                                          "SUM(tax_amount) as total_tax, AVG(total_amount) as avg_sale "
                                          "FROM sales WHERE DATE(created_at) BETWEEN '" + startDate + "' AND '" + endDate + "' "
                                          "AND sale_status = 'COMPLETED' GROUP BY DATE(created_at) ORDER BY DATE(created_at)";
                        std::vector<std::string> headers = {"Date", "Sales Count", "Total Revenue", "Discounts", "Tax", "Avg Sale"};
                        reportingModule.exportToCSV(query, headers, "sales_summary_" + startDate + "_to_" + endDate + ".csv", true);
                    } else if (exportChoice == 2) {
                        std::string content = "SALES SUMMARY REPORT\nPeriod: " + startDate + " to " + endDate + "\n";
                        reportingModule.exportToText(content, "sales_summary_" + startDate + "_to_" + endDate + ".txt");
                    } else if (exportChoice == 3) {
                        std::string query = "SELECT DATE(created_at) as sale_date, COUNT(*) as total_sales, "
                                          "SUM(total_amount) as total_revenue, SUM(discount_amount) as total_discounts, "
                                          "SUM(tax_amount) as total_tax, AVG(total_amount) as avg_sale "
                                          "FROM sales WHERE DATE(created_at) BETWEEN '" + startDate + "' AND '" + endDate + "' "
                                          "AND sale_status = 'COMPLETED' GROUP BY DATE(created_at) ORDER BY DATE(created_at)";
                        std::vector<std::string> headers = {"Date", "Sales Count", "Total Revenue", "Discounts", "Tax", "Avg Sale"};
                        reportingModule.exportToPDF(query, headers, "sales_summary_" + startDate + "_to_" + endDate + ".pdf", 
                                                    "Sales Summary Report", true, "Report Period: " + startDate + " to " + endDate);
                    }
                }
                Utils::pause();
                break;
            }
            
            case 2: {
                if (reportingModule.generateInventoryReport()) {
                    int exportChoice = MenuHandlers::getExportChoice();
                    if (exportChoice == 1) {
                        std::string query = "SELECT p.product_id, p.barcode, p.product_name, c.category_name, "
                                          "p.price, p.stock_quantity, "
                                          "(p.price * p.stock_quantity) as inventory_value, "
                                          "CASE WHEN p.price > 0 THEN ((p.price - p.cost) / p.price * 100) ELSE 0 END as profit_margin "
                                          "FROM products p LEFT JOIN categories c ON p.category_id = c.category_id "
                                          "WHERE p.is_active = TRUE ORDER BY p.product_name";
                        std::vector<std::string> headers = {"ID", "Barcode", "Product", "Category", "Price", "Stock", "Value", "Margin%"};
                        reportingModule.exportToCSV(query, headers, "inventory_report_" + Utils::getCurrentDate() + ".csv", true);
                    } else if (exportChoice == 2) {
                        std::string content = "INVENTORY STATUS REPORT\nGenerated: " + Utils::getCurrentDateTime() + "\n";
                        reportingModule.exportToText(content, "inventory_report_" + Utils::getCurrentDate() + ".txt");
                    } else if (exportChoice == 3) {
                        std::string query = "SELECT p.product_id, p.barcode, p.product_name, c.category_name, "
                                          "p.price, p.stock_quantity, "
                                          "(p.price * p.stock_quantity) as inventory_value, "
                                          "CASE WHEN p.price > 0 THEN ((p.price - p.cost) / p.price * 100) ELSE 0 END as profit_margin "
                                          "FROM products p LEFT JOIN categories c ON p.category_id = c.category_id "
                                          "WHERE p.is_active = TRUE ORDER BY p.product_name";
                        std::vector<std::string> headers = {"ID", "Barcode", "Product", "Category", "Price", "Stock", "Value", "Margin%"};
                        reportingModule.exportToPDF(query, headers, "inventory_report_" + Utils::getCurrentDate() + ".pdf", 
                                                    "Inventory Status Report", true);
                    }
                }
                Utils::pause();
                break;
            }
                
            case 3: {
                if (reportingModule.generateLowStockReport()) {
                    int exportChoice = MenuHandlers::getExportChoice();
                    if (exportChoice == 1) {
                        std::string query = "SELECT p.product_id, p.barcode, p.product_name, c.category_name, "
                                          "p.stock_quantity, p.reorder_level, COALESCE(p.supplier, 'N/A') as supplier "
                                          "FROM products p LEFT JOIN categories c ON p.category_id = c.category_id "
                                          "WHERE p.is_active = TRUE AND p.stock_quantity <= p.reorder_level "
                                          "ORDER BY (p.stock_quantity - p.reorder_level) ASC";
                        std::vector<std::string> headers = {"ID", "Barcode", "Product", "Category", "Stock", "Reorder", "Supplier"};
                        reportingModule.exportToCSV(query, headers, "low_stock_report_" + Utils::getCurrentDate() + ".csv", false);
                    } else if (exportChoice == 2) {
                        std::string content = "LOW STOCK ALERT REPORT\nGenerated: " + Utils::getCurrentDateTime() + "\n";
                        reportingModule.exportToText(content, "low_stock_report_" + Utils::getCurrentDate() + ".txt");
                    } else if (exportChoice == 3) {
                        std::string query = "SELECT p.product_id, p.barcode, p.product_name, c.category_name, "
                                          "p.stock_quantity, p.reorder_level, COALESCE(p.supplier, 'N/A') as supplier "
                                          "FROM products p LEFT JOIN categories c ON p.category_id = c.category_id "
                                          "WHERE p.is_active = TRUE AND p.stock_quantity <= p.reorder_level "
                                          "ORDER BY (p.stock_quantity - p.reorder_level) ASC";
                        std::vector<std::string> headers = {"ID", "Barcode", "Product", "Category", "Stock", "Reorder", "Supplier"};
                        reportingModule.exportToPDF(query, headers, "low_stock_report_" + Utils::getCurrentDate() + ".pdf", 
                                                    "Low Stock Alert Report", false);
                    }
                }
                Utils::pause();
                break;
            }
                
            case 4: {
                std::string startDate = getInput("Start Date (YYYY-MM-DD): ");
                std::string endDate = getInput("End Date (YYYY-MM-DD): ");
                if (reportingModule.generateEmployeePerformanceReport(startDate, endDate)) {
                    int exportChoice = MenuHandlers::getExportChoice();
                    if (exportChoice == 1) {
                        std::string query = "SELECT u.user_id, u.full_name, u.role, "
                                          "COUNT(s.sale_id) as total_sales, COALESCE(SUM(s.total_amount), 0) as total_revenue, "
                                          "COALESCE(AVG(s.total_amount), 0) as avg_sale_value "
                                          "FROM users u LEFT JOIN sales s ON u.user_id = s.user_id "
                                          "AND DATE(s.created_at) BETWEEN '" + startDate + "' AND '" + endDate + "' "
                                          "AND s.sale_status = 'COMPLETED' "
                                          "WHERE u.role IN ('Sales Associate', 'Store Manager', 'Admin', 'Superadmin') "
                                          "GROUP BY u.user_id, u.username, u.full_name, u.role ORDER BY total_revenue DESC";
                        std::vector<std::string> headers = {"ID", "Name", "Role", "Sales", "Revenue", "Avg Sale"};
                        reportingModule.exportToCSV(query, headers, "employee_performance_" + startDate + "_to_" + endDate + ".csv", true);
                    } else if (exportChoice == 2) {
                        std::string content = "EMPLOYEE PERFORMANCE REPORT\nPeriod: " + startDate + " to " + endDate + "\n";
                        reportingModule.exportToText(content, "employee_performance_" + startDate + "_to_" + endDate + ".txt");
                    } else if (exportChoice == 3) {
                        std::string query = "SELECT u.user_id, u.full_name, u.role, "
                                          "COUNT(DISTINCT s.sale_id) as total_sales, "
                                          "COALESCE(SUM(s.total_amount), 0) as total_revenue, "
                                          "COALESCE(AVG(s.total_amount), 0) as avg_sale "
                                          "FROM users u LEFT JOIN sales s ON u.user_id = s.user_id "
                                          "AND DATE(s.created_at) BETWEEN '" + startDate + "' AND '" + endDate + "' "
                                          "AND s.sale_status = 'COMPLETED' "
                                          "WHERE u.role IN ('Sales Associate', 'Store Manager', 'Admin', 'Superadmin') "
                                          "GROUP BY u.user_id, u.username, u.full_name, u.role ORDER BY total_revenue DESC";
                        std::vector<std::string> headers = {"ID", "Name", "Role", "Sales", "Revenue", "Avg Sale"};
                        reportingModule.exportToPDF(query, headers, "employee_performance_" + startDate + "_to_" + endDate + ".pdf", 
                                                    "Employee Performance Report", true, "Report Period: " + startDate + " to " + endDate);
                    }
                }
                Utils::pause();
                break;
            }
            
            case 5: {
                std::string date = getInput("Date (YYYY-MM-DD): ");
                if (reportingModule.generateDailySalesReport(date)) {
                    int exportChoice = MenuHandlers::getExportChoice();
                    if (exportChoice == 1) {
                        std::string query = "SELECT sale_number, s.created_at, u.full_name as cashier, "
                                          "subtotal, discount_amount, tax_amount, total_amount, payment_method "
                                          "FROM sales s JOIN users u ON s.user_id = u.user_id "
                                          "WHERE DATE(s.created_at) = '" + date + "' "
                                          "AND s.sale_status = 'COMPLETED' ORDER BY s.created_at";
                        std::vector<std::string> headers = {"Sale#", "Time", "Cashier", "Subtotal", "Discount", "Tax", "Total", "Payment"};
                        reportingModule.exportToCSV(query, headers, "daily_sales_" + date + ".csv", true);
                    } else if (exportChoice == 2) {
                        std::string content = "DAILY SALES REPORT\nDate: " + date + "\n";
                        reportingModule.exportToText(content, "daily_sales_" + date + ".txt");
                    } else if (exportChoice == 3) {
                        std::string query = "SELECT s.sale_number, TIME(s.created_at) as sale_time, u.full_name as cashier, "
                                          "s.subtotal, s.discount_amount, s.tax_amount, s.total_amount, s.payment_method "
                                          "FROM sales s JOIN users u ON s.user_id = u.user_id "
                                          "WHERE DATE(s.created_at) = '" + date + "' "
                                          "AND s.sale_status = 'COMPLETED' ORDER BY s.created_at";
                        std::vector<std::string> headers = {"Sale#", "Time", "Cashier", "Subtotal", "Discount", "Tax", "Total", "Payment"};
                        reportingModule.exportToPDF(query, headers, "daily_sales_" + date + ".pdf", 
                                                    "Daily Sales Report", true, "Report Date: " + date);
                    }
                }
                Utils::pause();
                break;
            }
            
            case 6: {
                int month = getIntInput("Month (1-12): ", 1, 12);
                int year = getIntInput("Year: ", 2000, 2100);
                if (reportingModule.generateMonthlySalesReport(month, year)) {
                    int exportChoice = MenuHandlers::getExportChoice();
                    if (exportChoice == 1) {
                        std::string monthStr = (month < 10 ? "0" : "") + std::to_string(month);
                        std::string query = "SELECT DATE(created_at) as sale_date, COUNT(*) as total_sales, "
                                          "SUM(total_amount) as total_revenue FROM sales "
                                          "WHERE MONTH(created_at) = " + std::to_string(month) + " "
                                          "AND YEAR(created_at) = " + std::to_string(year) + " "
                                          "AND sale_status = 'COMPLETED' GROUP BY DATE(created_at) ORDER BY DATE(created_at)";
                        std::vector<std::string> headers = {"Day", "Sales Count", "Revenue"};
                        reportingModule.exportToCSV(query, headers, "monthly_sales_" + std::to_string(year) + "_" + monthStr + ".csv", true);
                    } else if (exportChoice == 2) {
                        std::string monthStr = (month < 10 ? "0" : "") + std::to_string(month);
                        std::string content = "MONTHLY SALES REPORT\nMonth: " + monthStr + "/" + std::to_string(year) + "\n";
                        reportingModule.exportToText(content, "monthly_sales_" + std::to_string(year) + "_" + monthStr + ".txt");
                    } else if (exportChoice == 3) {
                        std::string monthStr = (month < 10 ? "0" : "") + std::to_string(month);
                        std::string query = "SELECT DAY(created_at) as day, COUNT(*) as sales_count, SUM(total_amount) as revenue "
                                          "FROM sales WHERE MONTH(created_at) = " + std::to_string(month) + " "
                                          "AND YEAR(created_at) = " + std::to_string(year) + " "
                                          "AND sale_status = 'COMPLETED' GROUP BY DATE(created_at) ORDER BY DATE(created_at)";
                        std::vector<std::string> headers = {"Day", "Sales Count", "Revenue"};
                        std::string monthNames[] = {"", "January", "February", "March", "April", "May", "June", 
                                                    "July", "August", "September", "October", "November", "December"};
                        reportingModule.exportToPDF(query, headers, "monthly_sales_" + std::to_string(year) + "_" + monthStr + ".pdf", 
                                                    "Monthly Sales Report", true, "Report Period: " + monthNames[month] + " " + std::to_string(year));
                    }
                }
                Utils::pause();
                break;
            }
            
            case 7: {
                std::string startDate = getInput("Start Date (YYYY-MM-DD): ");
                std::string endDate = getInput("End Date (YYYY-MM-DD): ");
                if (reportingModule.generateProductPerformanceReport(startDate, endDate)) {
                    int exportChoice = MenuHandlers::getExportChoice();
                    if (exportChoice == 1) {
                        std::string query = "SELECT p.product_id, p.product_name, c.category_name, "
                                          "SUM(si.quantity) as total_sold, SUM(si.total) as total_revenue "
                                          "FROM sale_items si JOIN sales s ON si.sale_id = s.sale_id "
                                          "JOIN products p ON si.product_id = p.product_id "
                                          "LEFT JOIN categories c ON p.category_id = c.category_id "
                                          "WHERE DATE(s.created_at) BETWEEN '" + startDate + "' AND '" + endDate + "' "
                                          "AND s.sale_status = 'COMPLETED' "
                                          "GROUP BY p.product_id, p.product_name, c.category_name "
                                          "ORDER BY total_revenue DESC LIMIT 50";
                        std::vector<std::string> headers = {"Product ID", "Product", "Category", "Units Sold", "Revenue"};
                        reportingModule.exportToCSV(query, headers, "product_performance_" + startDate + "_to_" + endDate + ".csv", true);
                    } else if (exportChoice == 2) {
                        std::string content = "PRODUCT PERFORMANCE REPORT\nPeriod: " + startDate + " to " + endDate + "\n";
                        reportingModule.exportToText(content, "product_performance_" + startDate + "_to_" + endDate + ".txt");
                    } else if (exportChoice == 3) {
                        std::string query = "SELECT p.product_id, p.product_name, c.category_name, "
                                          "SUM(si.quantity) as units_sold, SUM(si.quantity * si.unit_price) as total_revenue "
                                          "FROM products p LEFT JOIN sale_items si ON p.product_id = si.product_id "
                                          "LEFT JOIN sales s ON si.sale_id = s.sale_id LEFT JOIN categories c ON p.category_id = c.category_id "
                                          "WHERE DATE(s.created_at) BETWEEN '" + startDate + "' AND '" + endDate + "' "
                                          "AND s.sale_status = 'COMPLETED' "
                                          "GROUP BY p.product_id, p.product_name, c.category_name "
                                          "ORDER BY total_revenue DESC LIMIT 50";
                        std::vector<std::string> headers = {"Product ID", "Product", "Category", "Units Sold", "Revenue"};
                        reportingModule.exportToPDF(query, headers, "product_performance_" + startDate + "_to_" + endDate + ".pdf", 
                                                    "Product Performance Report", true, "Report Period: " + startDate + " to " + endDate);
                    }
                }
                Utils::pause();
                break;
            }
            
            case 8: {
                // Business Analytics Dashboard - AI powered overview
                AIAnalytics aiAnalytics(reportingModule.getCurrentUser());
                
                // Get current date for display
                time_t now = time(0);
                tm ltm_struct;
                tm* ltm;
                #ifdef _WIN32
                    localtime_s(&ltm_struct, &now);
                    ltm = &ltm_struct;
                #else
                    ltm = localtime(&now);
                #endif
                char dateBuffer[20];
                strftime(dateBuffer, sizeof(dateBuffer), "%Y-%m-%d", ltm);
                std::string currentDate(dateBuffer);
                
                // Calculate 30 days ago for data range
                time_t thirtyDaysAgo = now - (30LL * 24 * 60 * 60);
                tm thirtyDaysAgoTm_struct;
                tm* thirtyDaysAgoTm;
                #ifdef _WIN32
                    localtime_s(&thirtyDaysAgoTm_struct, &thirtyDaysAgo);
                    thirtyDaysAgoTm = &thirtyDaysAgoTm_struct;
                #else
                    thirtyDaysAgoTm = localtime(&thirtyDaysAgo);
                #endif
                char startDateBuffer[20];
                strftime(startDateBuffer, sizeof(startDateBuffer), "%Y-%m-%d", thirtyDaysAgoTm);
                std::string startDate(startDateBuffer);
                
                Utils::clearScreen();
                std::cout << "\n========================================" << std::endl;
                std::cout << "  BUSINESS ANALYTICS DASHBOARD (AI)" << std::endl;
                std::cout << "========================================" << std::endl;
                std::cout << "Data Period: Last 30 Days" << std::endl;
                std::cout << "Date Range: " << startDate << " to " << currentDate << std::endl;
                std::cout << "Generated: " << currentDate << std::endl;
                std::cout << UI::COLOR_BRIGHT_CYAN << std::string(40, '=') << UI::COLOR_RESET << "\n" << std::endl;
                
                aiAnalytics.displayAnalyticsDashboard();
                Utils::pause();
                break;
            }
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error in reporting: " << e.what() << std::endl;
        Utils::pause();
    } catch (...) {
        std::cerr << "Unknown error in reporting" << std::endl;
        Utils::pause();
    }
}

void MenuHandlers::handleAIFeatures(User* currentUser, AuthManager* authManager) {
    try {
        Utils::clearScreen();
        UI::printHeader("AI FEATURES", 60);
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. " << UI::ICON_AI << " Inventory Forecasting & Demand Prediction" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. " << UI::ICON_AI << " Sales Analytics & Trends" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. " << UI::ICON_LOGOUT << " Back to Main Menu" << UI::COLOR_RESET << std::endl;
        UI::printLine('=', 60);
        
        int choice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 2);
        
        switch (choice) {
            case 0:
                return;
                
            case 1: {
                // AI Inventory Forecasting
                AIForecasting aiForec(currentUser);
                
                Utils::clearScreen();
                UI::printSectionTitle("=== Inventory Forecasting ===");
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. " << UI::ICON_CHART << " Forecast Single Product" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. " << UI::ICON_ALERTS << " Reorder Recommendations" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. " << UI::ICON_ALERTS << " Critical Stock Alerts" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. " << UI::ICON_AI << " Predict Stockout Date" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. " << UI::ICON_LOGOUT << " Back" << UI::COLOR_RESET << std::endl;
                
                int forecChoice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 4);
                
                switch (forecChoice) {
                    case 1: {
                        // Show products table first
                        Utils::clearScreen();
                        UI::printHeader("AVAILABLE PRODUCTS", 60);
                        InventoryManager invManager(currentUser);
                        auto products = invManager.getAllProducts();
                        invManager.displayProducts(products);
                        std::cout << "\n";
                        
                        UI::printInfo("Enter 0 to cancel");
                        bool validProduct = false;
                        while (!validProduct) {
                            int productId = getIntInput("Product ID: ", 0);
                            if (productId == 0) {
                                UI::printInfo("Operation cancelled.");
                                Utils::pause();
                                break;
                            }
                            
                            // Validate product exists
                            bool productExists = false;
                            for (const auto& prod : products) {
                                if (prod->getProductId() == productId) {
                                    productExists = true;
                                    break;
                                }
                            }
                            
                            if (!productExists) {
                                UI::printError("Product ID not found. Please enter a valid Product ID from the list above.");
                                continue;
                            }
                            
                            validProduct = true;
                            auto forecast = aiForec.forecastDemand(productId, 30);
                            std::vector<ForecastResult> forecasts = {forecast};
                            aiForec.displayForecast(forecasts);
                            Utils::pause();
                        }
                        break;
                    }
                    case 2: {
                        auto forecasts = aiForec.getReorderRecommendations();
                        aiForec.displayForecast(forecasts);
                        Utils::pause();
                        break;
                    }
                    case 3: {
                        auto alerts = aiForec.getCriticalStockAlerts();
                        aiForec.displayForecast(alerts);
                        Utils::pause();
                        break;
                    }
                    case 4: {
                        // Show products table first
                        Utils::clearScreen();
                        UI::printHeader("AVAILABLE PRODUCTS", 60);
                        InventoryManager invManager(currentUser);
                        auto products = invManager.getAllProducts();
                        invManager.displayProducts(products);
                        std::cout << "\n";
                        
                        UI::printInfo("Enter 0 to cancel");
                        bool validProduct = false;
                        while (!validProduct) {
                            int productId = getIntInput("Product ID: ", 0);
                            if (productId == 0) {
                                UI::printInfo("Operation cancelled.");
                                Utils::pause();
                                break;
                            }
                            
                            // Validate product exists
                            bool productExists = false;
                            for (const auto& prod : products) {
                                if (prod->getProductId() == productId) {
                                    productExists = true;
                                    break;
                                }
                            }
                            
                            if (!productExists) {
                                UI::printError("Product ID not found. Please enter a valid Product ID from the list above.");
                                continue;
                            }
                            
                            validProduct = true;
                            std::string prediction = aiForec.predictStockoutDate(productId);
                            std::cout << "\nStockout Prediction: " << prediction << std::endl;
                            Utils::pause();
                        }
                        break;
                    }
                }
                break;
            }
            
            case 2: {
                // AI Sales Analytics
                AIAnalytics aiAnalytics(currentUser);
                
                Utils::clearScreen();
                UI::printSectionTitle("=== Sales Analytics ===");
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. " << UI::ICON_CHART << " Sales Trend Analysis" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. " << UI::ICON_AI << " Predict Next Period Sales" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. " << UI::ICON_CUSTOMER << " Customer Segment Analysis" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. " << UI::ICON_PACKAGE << " Top Products" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "5. " << UI::ICON_ALERTS << " Underperforming Products" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "6. " << UI::ICON_AI << " Customer LTV & Churn Insights" << UI::COLOR_RESET << std::endl;
                std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. " << UI::ICON_LOGOUT << " Back" << UI::COLOR_RESET << std::endl;
                
                int analyticsChoice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 6);
                
                switch (analyticsChoice) {
                    case 1: {
                        std::string startDate = getInput("Start Date (YYYY-MM-DD): ");
                        std::string endDate = getInput("End Date (YYYY-MM-DD): ");
                        auto trend = aiAnalytics.analyzeSalesTrend(startDate, endDate, "Daily");
                        aiAnalytics.displayTrendAnalysis(trend);
                        Utils::pause();
                        break;
                    }
                    case 2: {
                        int daysBack = getIntInput("Days back for analysis (7-90): ", 7, 90);
                        double prediction = aiAnalytics.predictNextPeriodSales(daysBack);
                        std::cout << "\nPredicted Next Period Sales: $" 
                                  << std::fixed << std::setprecision(2) << prediction << std::endl;
                        Utils::pause();
                        break;
                    }
                    case 3: {
                        auto segments = aiAnalytics.analyzeCustomerSegments();
                        aiAnalytics.displaySegmentAnalysis(segments);
                        Utils::pause();
                        break;
                    }
                    case 4: {
                        // Top Products Submenu
                        Utils::clearScreen();
                        UI::printSectionTitle("=== TOP PRODUCTS ANALYSIS ===");
                        std::cout << "Select Ranking Criteria:" << std::endl;
                        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. Top 5 by Revenue (Highest earning products)" << UI::COLOR_RESET << std::endl;
                        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. Top 5 by Units Sold (Most popular products)" << UI::COLOR_RESET << std::endl;
                        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. Top 5 by Profit Margin (Most profitable products)" << UI::COLOR_RESET << std::endl;
                        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. Custom Top N by Revenue" << UI::COLOR_RESET << std::endl;
                        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. Back" << UI::COLOR_RESET << std::endl;
                        
                        int topChoice = getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, 4);
                        
                        switch (topChoice) {
                            case 1: {
                                // Top 5 by Revenue
                                auto products = aiAnalytics.getTopProducts(5);
                                
                                UI::printSectionTitle("=== TOP 5 PRODUCTS (RANKED BY REVENUE) ===");
                                std::cout << "These products generated the highest total revenue\n" << std::endl;
                                
                                std::cout << std::left << std::setw(5) << "Rank" 
                                          << std::setw(35) << "Product Name"
                                          << std::setw(15) << "Revenue"
                                          << std::setw(12) << "Units Sold"
                                          << std::setw(15) << "Rating" << std::endl;
                                std::cout << UI::COLOR_CYAN << std::string(82, '-') << UI::COLOR_RESET << std::endl;
                                
                                for (int i = 0; i < static_cast<int>(products.size()); i++) {
                                    std::cout << std::left << std::setw(5) << (i+1) 
                                              << std::setw(35) << products[i].productName 
                                              << std::setw(15) << Utils::formatCurrency(products[i].revenue)
                                              << std::setw(12) << products[i].unitsSold
                                              << std::setw(15) << products[i].performanceRating << std::endl;
                                }
                                Utils::pause();
                                break;
                            }
                            case 2: {
                                // Top 5 by Units Sold
                                auto products = aiAnalytics.getTopProductsByUnitsSold(5);
                                
                                UI::printSectionTitle("=== TOP 5 PRODUCTS (RANKED BY UNITS SOLD) ===");
                                std::cout << "These are the best-selling products by quantity\n" << std::endl;
                                
                                std::cout << std::left << std::setw(5) << "Rank" 
                                          << std::setw(35) << "Product Name"
                                          << std::setw(12) << "Units Sold"
                                          << std::setw(15) << "Revenue"
                                          << std::setw(15) << "Rating" << std::endl;
                                std::cout << UI::COLOR_CYAN << std::string(82, '-') << UI::COLOR_RESET << std::endl;
                                
                                for (int i = 0; i < static_cast<int>(products.size()); i++) {
                                    std::cout << std::left << std::setw(5) << (i+1) 
                                              << std::setw(35) << products[i].productName 
                                              << std::setw(12) << products[i].unitsSold
                                              << std::setw(15) << Utils::formatCurrency(products[i].revenue)
                                              << std::setw(15) << products[i].performanceRating << std::endl;
                                }
                                Utils::pause();
                                break;
                            }
                            case 3: {
                                // Top 5 by Profit Margin
                                auto products = aiAnalytics.getTopProductsByProfit(5);
                                
                                UI::printSectionTitle("=== TOP 5 PRODUCTS (RANKED BY PROFIT MARGIN) ===");
                                std::cout << "These products have the highest profit margins\n" << std::endl;
                                
                                std::cout << std::left << std::setw(5) << "Rank" 
                                          << std::setw(35) << "Product Name"
                                          << std::setw(15) << "Profit Margin"
                                          << std::setw(15) << "Revenue"
                                          << std::setw(15) << "Rating" << std::endl;
                                std::cout << UI::COLOR_CYAN << std::string(82, '-') << UI::COLOR_RESET << std::endl;
                                
                                for (int i = 0; i < static_cast<int>(products.size()); i++) {
                                    std::cout << std::left << std::setw(5) << (i+1) 
                                              << std::setw(35) << products[i].productName 
                                              << std::setw(15) << (std::to_string((int)products[i].profitMargin) + "%")
                                              << std::setw(15) << Utils::formatCurrency(products[i].revenue)
                                              << std::setw(15) << products[i].performanceRating << std::endl;
                                }
                                Utils::pause();
                                break;
                            }
                            case 4: {
                                // Custom Top N by Revenue
                                int topN = getIntInput("How many products (1-20): ", 1, 20);
                                auto products = aiAnalytics.getTopProducts(topN);
                                
                                std::string title = "=== Top " + std::to_string(topN) + " Products (RANKED BY REVENUE) ===";
                                UI::printSectionTitle(title);
                                std::cout << "Products are ranked by total revenue generated\n" << std::endl;
                                
                                std::cout << std::left << std::setw(5) << "Rank" 
                                          << std::setw(35) << "Product Name"
                                          << std::setw(15) << "Revenue"
                                          << std::setw(12) << "Units Sold"
                                          << std::setw(15) << "Rating" << std::endl;
                                std::cout << UI::COLOR_CYAN << std::string(82, '-') << UI::COLOR_RESET << std::endl;
                                
                                for (int i = 0; i < static_cast<int>(products.size()); i++) {
                                    std::cout << std::left << std::setw(5) << (i+1) 
                                              << std::setw(35) << products[i].productName 
                                              << std::setw(15) << Utils::formatCurrency(products[i].revenue)
                                              << std::setw(12) << products[i].unitsSold
                                              << std::setw(15) << products[i].performanceRating << std::endl;
                                }
                                Utils::pause();
                                break;
                            }
                        }
                        break;
                    }
                    case 5: {
                        auto products = aiAnalytics.getUnderperformingProducts(10);
                        
                        UI::printSectionTitle("=== Underperforming Products (RANKED BY LOWEST REVENUE) ===");
                        std::cout << "Products with low sales volume or revenue\n" << std::endl;
                        
                        for (int i = 0; i < static_cast<int>(products.size()); i++) {
                            std::cout << (i+1) << ". " << products[i].productName 
                                      << " - Revenue: " << Utils::formatCurrency(products[i].revenue)
                                      << " - " << products[i].unitsSold << " units sold"
                                      << " ($" << std::fixed << std::setprecision(2) 
                                      << products[i].revenue << ")" << std::endl;
                        }
                        Utils::pause();
                        break;
                    }
                    case 6: {
                        // Customer Lifetime Value & Churn Insights
                        Utils::clearScreen();
                        UI::printSectionTitle("=== [AI] Customer LTV & Churn Insights ===");
                        UI::printInfo("This tool estimates how valuable a customer is over time and how likely they are to stop buying.");
                        std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_CYAN
                                  << "- Lifetime Value (LTV): Estimated total spending over the next few years" 
                                  << UI::COLOR_RESET << std::endl;
                        std::cout << UI::getLeftPadding(30) << UI::COLOR_BRIGHT_CYAN
                                  << "- Churn Risk: Chance this customer will become inactive soon" 
                                  << UI::COLOR_RESET << std::endl;
                        UI::printInfo("Tip: Use high-LTV + high-risk customers for special retention offers.");
                        std::cout << "\n";
                        
                        // Show customers table first
                        UI::printHeader("AVAILABLE CUSTOMERS", 60);
                    UI::printInfo("Loading customers...");
                    CustomerManager customerManager(currentUser);
                    auto customers = customerManager.getAllCustomers();
                    customerManager.displayCustomers(customers);
                        std::cout << "\n";
                        
                        UI::printInfo("Enter 0 to cancel");
                        int customerId = getIntInput("Customer ID: ", 0);
                        if (customerId == 0) {
                            UI::printInfo("Operation cancelled.");
                            Utils::pause();
                            break;
                        }
                        
                        // Strict validation: Check if customer exists and is active
                        auto customer = customerManager.getCustomer(customerId);
                        if (!customer) {
                            UI::printError("Customer ID not found or inactive. Please enter a valid Customer ID from the list above.");
                            Utils::pause();
                            break;
                        }
                        
                        // Calculate LTV and churn risk
                        double ltv = aiAnalytics.calculateCustomerLTV(customerId);
                        double churnRisk = aiAnalytics.predictChurnRisk(customerId);
                        
                        std::cout << "\n" << UI::COLOR_BRIGHT_CYAN << "Customer ID: " << customerId 
                                  << " | Name: " << customer->name << UI::COLOR_RESET << std::endl;
                        std::cout << "Estimated Lifetime Value (LTV): " 
                                  << Utils::formatCurrency(ltv) << std::endl;
                        
                        double churnPercent = churnRisk * 100.0;
                        std::ostringstream oss;
                        oss << "Predicted Churn Risk: " << std::fixed << std::setprecision(1)
                            << churnPercent << "%";
                        
                        if (churnRisk >= 0.7) {
                            UI::printError(oss.str() + " [HIGH RISK] - Consider win-back campaigns.");
                        } else if (churnRisk >= 0.4) {
                            UI::printWarning(oss.str() + " [MEDIUM RISK] - Monitor and engage.");
                        } else {
                            UI::printSuccess(oss.str() + " [LOW RISK] - Customer is stable.");
                        }
                        
                        Utils::pause();
                        break;
                    }
                }
                break;
            }
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error in AI features: " << e.what() << std::endl;
        Utils::pause();
    } catch (...) {
        std::cerr << "Unknown error in AI features" << std::endl;
        Utils::pause();
    }
}

std::string MenuHandlers::getInput(const std::string& prompt) {
    try {
        // Get timeout from config
        Config* config = Config::getInstance();
        int timeoutSeconds = config ? config->SESSION_TIMEOUT_SECONDS : 120;
        
        // Format prompt
        std::string formattedPrompt;
        if (prompt.find("\033[") == std::string::npos) {
            formattedPrompt = std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_YELLOW + prompt + UI::COLOR_RESET;
        } else {
            formattedPrompt = prompt;
        }
        
        // Use timeout-aware input if auth manager is set and user is logged in
        // This provides true idle detection while preserving UI formatting
        std::string input;
        if (globalAuthManager && globalAuthManager->isLoggedIn()) {
            input = getInputWithTimeout(formattedPrompt, timeoutSeconds, globalAuthManager);
            if (input == "__TIMEOUT__") {
                return "";  // Timeout occurred, return empty to trigger logout
            }
        } else {
            // No timeout checking if not logged in
            std::cout << formattedPrompt;
            std::getline(std::cin, input);
        }
        
        return Utils::trim(input);
    } catch (...) {
        std::cin.clear();
        return "";
    }
}

// Helper function to check if timeout occurred and handle logout
bool MenuHandlers::checkTimeout(int value) {
    if (value == -999) {
        Utils::clearScreen();
        std::cout << "\n";
        UI::printLine('=', 80);
        UI::printCentered("⏱️  SESSION TIMEOUT - AUTO LOGOUT  ⏱️", UI::COLOR_BRIGHT_RED + UI::COLOR_BOLD);
        UI::printLine('=', 80);
        UI::printError("Your session has expired due to inactivity.");
        UI::printInfo("Please log in again to continue.");
        Utils::pause();
        if (globalAuthManager) {
            globalAuthManager->logout();
        }
        return true;
    }
    return false;
}

int MenuHandlers::getIntInput(const std::string& prompt, int min, int max) {
    std::string input;
    int result;
    
    // Get timeout from config
    Config* config = Config::getInstance();
    int timeoutSeconds = config ? config->SESSION_TIMEOUT_SECONDS : 120;
    
    while (true) {
        try {
            // Format prompt
            std::string formattedPrompt;
            if (prompt.find("\033[") == std::string::npos) {
                formattedPrompt = std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_YELLOW + prompt + UI::COLOR_RESET;
            } else {
                formattedPrompt = prompt;
            }
            
            // Use timeout-aware input if auth manager is set and user is logged in
            if (globalAuthManager && globalAuthManager->isLoggedIn()) {
                input = getInputWithTimeout(formattedPrompt, timeoutSeconds, globalAuthManager);
                if (input == "__TIMEOUT__") {
                    return -999;  // Timeout occurred, return special value
                }
            } else {
                // No timeout checking if not logged in
                std::cout << formattedPrompt;
                std::getline(std::cin, input);
            }
            
            input = Utils::trim(input);
            
            if (input.empty()) {
                UI::printWarning("Input cannot be empty. Please try again.");
                continue;
            }
            
            if (Utils::safeStringToInt(input, result)) {
                // No validation if both are -1 (accept any integer)
                if (min == -1 && max == -1) {
                    return result;
                }
                
                // Only min specified (max = -1 means no upper limit)
                if (min != -1 && max == -1) {
                    if (result >= min) {
                        return result;
                    }
                    UI::printWarning("Please enter a number >= " + std::to_string(min));
                    UI::printTip("Example: " + std::to_string(min) + " or higher");
                    continue;
                }
                
                // Both min and max specified
                if (min != -1 && max != -1) {
                    if (result >= min && result <= max) {
                        return result;
                    }
                    UI::printWarning("Please enter a number between " + std::to_string(min) + " and " + std::to_string(max));
                    UI::printTip("Example: " + std::to_string(min) + " or " + std::to_string(max));
                    continue;
                }
                
                // Only max specified (min = -1)
                if (min == -1 && max != -1) {
                    if (result <= max) {
                        return result;
                    }
                    UI::printWarning("Please enter a number <= " + std::to_string(max));
                    UI::printTip("Example: " + std::to_string(max) + " or lower");
                    continue;
                }
            } else {
                UI::printWarning("Invalid input! Please enter NUMBERS ONLY.");
                if (min != -1) {
                    UI::printTip("Example: " + std::to_string(min));
                } else {
                    UI::printTip("Example: 123");
                }
            }
        } catch (...) {
            UI::printError("Unexpected error. Please try again.");
            std::cin.clear();
            std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
        }
    }
}

int MenuHandlers::getExportChoice() {
    std::cout << "\n";
    UI::printSectionTitle("=== Export Report ===");
    std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. Export to CSV (Excel)" << UI::COLOR_RESET << std::endl;
    std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. Export to Text (Notepad)" << UI::COLOR_RESET << std::endl;
    std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. Export to PDF" << UI::COLOR_RESET << std::endl;
    std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. No Export" << UI::COLOR_RESET << std::endl;
    UI::printLine('=', 60);
    std::cout << std::endl;
    return MenuHandlers::getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 1, 4);
}

double MenuHandlers::getDoubleInput(const std::string& prompt, double min, double max) {
    std::string input;
    double result;
    
    // Get timeout from config
    Config* config = Config::getInstance();
    int timeoutSeconds = config ? config->SESSION_TIMEOUT_SECONDS : 120;
    
    while (true) {
        try {
            // Format prompt
            std::string formattedPrompt;
            if (prompt.find("\033[") == std::string::npos) {
                formattedPrompt = std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_YELLOW + prompt + UI::COLOR_RESET;
            } else {
                formattedPrompt = prompt;
            }
            
            // Use timeout-aware input if auth manager is set and user is logged in
            if (globalAuthManager && globalAuthManager->isLoggedIn()) {
                input = getInputWithTimeout(formattedPrompt, timeoutSeconds, globalAuthManager);
                if (input == "__TIMEOUT__") {
                    return -999;  // Timeout occurred, return special value
                }
            } else {
                // No timeout checking if not logged in
                std::cout << formattedPrompt;
                std::getline(std::cin, input);
            }
            
            input = Utils::trim(input);
            
            if (input.empty()) {
                UI::printWarning("Input cannot be empty. Please try again.");
                continue;
            }
            
            if (Utils::safeStringToDouble(input, result)) {
                if (result >= min && result <= max) {
                    return result;
                }
                std::ostringstream oss;
                oss << std::fixed << std::setprecision(2) << "Amount must be between $" << min << " and $" << max;
                UI::printWarning(oss.str());
                UI::printTip("Example: 100.50 or 1500.75");
            } else {
                UI::printWarning("Invalid input! Please enter a DECIMAL NUMBER.");
                UI::printTip("Examples: 10.50, 100.00, 2500.99");
            }
        } catch (...) {
            UI::printError("Unexpected error. Please try again.");
            std::cin.clear();
            std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
        }
    }
}

std::string MenuHandlers::selectSupplier() {
    try {
        Utils::clearScreen();
        UI::printHeader("SELECT SUPPLIER", 60);
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_WHITE << "Common DIOR Suppliers:" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "1. Dior Paris (Main Headquarters)" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "2. Dior Beauty / Christian Dior Parfums" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "3. LVMH Fashion Group" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "4. Dior Singapore (Asia Pacific)" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "5. Dior Hong Kong (Greater China)" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "6. Dior New York (Americas)" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "7. Dior London (Europe)" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "8. [Custom] Enter your own supplier name" << UI::COLOR_RESET << std::endl;
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN << "0. Cancel" << UI::COLOR_RESET << std::endl;
        UI::printLine('=', 60);
        
        int choice = getIntInput("Select supplier (0-8): ", 0, 8);
        
        switch (choice) {
            case 0:
                return "0";  // Cancel indicator
            case 1:
                return "Dior Paris";
            case 2:
                return "Dior Beauty";
            case 3:
                return "LVMH Fashion Group";
            case 4:
                return "Dior Singapore";
            case 5:
                return "Dior Hong Kong";
            case 6:
                return "Dior New York";
            case 7:
                return "Dior London";
            case 8: {
                UI::printInfo("Enter custom supplier name (or 0 to cancel)");
                std::string customSupplier = getInput("Supplier Name: ");
                if (customSupplier.empty() || customSupplier == "0") {
                    UI::printWarning("Operation cancelled.");
                    return "0";
                }
                UI::printSuccess("Custom supplier: " + customSupplier);
                return customSupplier;
            }
            default:
                return "Dior Paris";  // Default fallback
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error selecting supplier: " << e.what() << std::endl;
        return "Dior Paris";  // Safe default
    } catch (...) {
        std::cerr << "Unknown error selecting supplier" << std::endl;
        return "Dior Paris";  // Safe default
    }
}

// =========================================================================
// CENTERED MENU HELPER FUNCTIONS
// =========================================================================

void MenuHandlers::printMenuHeader(const std::string& title) {
    std::string leftPad = UI::getLeftPadding(static_cast<int>(title.length()) + 4);
    std::cout << "\n" << leftPad << UI::COLOR_BRIGHT_CYAN << UI::COLOR_BOLD
              << "========== " << title << " ==========" << UI::COLOR_RESET << std::endl;
}

void MenuHandlers::printMenuOptions(const std::vector<std::string>& options) {
    if (options.empty()) return;
    
    // Find the longest option for consistent width
    size_t maxLen = 0;
    for (const auto& opt : options) {
        if (opt.length() > maxLen) maxLen = opt.length();
    }
    
    std::string leftPad = UI::getLeftPadding(static_cast<int>(maxLen) + 2);
    
    for (const auto& option : options) {
        std::cout << leftPad << UI::COLOR_BRIGHT_GREEN << option << UI::COLOR_RESET << std::endl;
    }
    
    // Print separator
    std::cout << leftPad << UI::COLOR_BRIGHT_CYAN 
              << std::string(maxLen + 20, '=') << UI::COLOR_RESET << std::endl;
}

void MenuHandlers::printSectionTitle(const std::string& title) {
    std::string leftPad = UI::getLeftPadding(static_cast<int>(title.length()));
    std::cout << "\n" << leftPad << UI::COLOR_BRIGHT_YELLOW << UI::COLOR_BOLD
              << "=== " << title << " ===" << UI::COLOR_RESET << std::endl;
}

void MenuHandlers::handleChangePassword(UserManager& userManager, User* currentUser) {
    try {
        if (!currentUser) {
            UI::printError("No user logged in");
            Utils::pause();
            return;
        }
        
        Utils::clearScreen();
        UI::printHeader("CHANGE PASSWORD", 60);
        UI::printSectionTitle("=== Change My Password ===");
        UI::printInfo("Enter 0 at any prompt to cancel");
        
        std::cout << std::string(UI::getLeftPadding(30)) << UI::COLOR_BRIGHT_YELLOW << "Current Password: " << UI::COLOR_RESET;
        std::string oldPassword = Utils::getPasswordInput();
        std::cout << std::endl;
        
        if (oldPassword == "0") {
            UI::printInfo("Operation cancelled.");
            Utils::pause();
            return;
        }
        
        std::cout << std::string(UI::getLeftPadding(30)) << UI::COLOR_BRIGHT_YELLOW << "New Password: " << UI::COLOR_RESET;
        std::string newPassword = Utils::getPasswordInput();
        std::cout << std::endl;
        
        if (newPassword == "0") {
            UI::printInfo("Operation cancelled.");
            Utils::pause();
            return;
        }
        
        std::cout << std::string(UI::getLeftPadding(30)) << UI::COLOR_BRIGHT_YELLOW << "Confirm New Password: " << UI::COLOR_RESET;
        std::string confirmPassword = Utils::getPasswordInput();
        std::cout << std::endl;
        
        if (confirmPassword == "0") {
            UI::printInfo("Operation cancelled.");
            Utils::pause();
            return;
        }
        
        if (newPassword != confirmPassword) {
            UI::printError("New passwords do not match. Please try again.");
            Utils::pause();
            return;
        }
        
        if (userManager.changePassword(currentUser->getUserId(), oldPassword, newPassword)) {
            UI::printSuccess("Password changed successfully!");
        } else {
            UI::printError("Failed to change password. Please check your current password and try again.");
        }
        
        Utils::pause();
        
    } catch (const std::exception& e) {
        std::cerr << "Error changing password: " << e.what() << std::endl;
        Utils::pause();
    } catch (...) {
        std::cerr << "Unknown error changing password" << std::endl;
        Utils::pause();
    }
}

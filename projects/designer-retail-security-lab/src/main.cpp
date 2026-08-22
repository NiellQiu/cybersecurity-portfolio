#include "Database.h"
#include "Config.h"
#include "AuthManager.h"
#include "UserManager.h"
#include "InventoryManager.h"
#include "SalesModule.h"
#include "ReportingModule.h"
#include "CustomerManager.h"
#include "MenuHandlers.h"
#include "Logger.h"
#include "Utils.h"
#include <iostream>
#include <iomanip>
#include <string>
#include <limits>
#include <memory>

// Fix Windows max/min macro conflicts
#ifdef _WIN32
#undef max
#undef min
#endif

// Windows UTF-8 console support
#ifdef _WIN32
#include <windows.h>
#endif

// Function prototypes for menu displays and login (kept in main.cpp)
void displayMainMenu();
void displaySuperadminMenu();
void displayAdminMenu();
void displayStoreManagerMenu();
void displaySalesAssociateMenu();
bool handleLogin(AuthManager& authManager);

int main() {
    // Fix Windows console UTF-8 support (stops garbled characters)
    #ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    // Enable colors in Windows console
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD dwMode = 0;
    GetConsoleMode(hOut, &dwMode);
    dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOut, dwMode);
    #endif
    
    try {
        // Enable colors (cross-platform)
        UI::enableColors();
        
        // Display beautiful startup header
        std::cout << "\n";
        UI::printHeader("DESIGNER RETAIL MANAGEMENT SYSTEM", 60);
        UI::printCentered("Version 1.0.0 - Professional Edition", UI::COLOR_BRIGHT_CYAN);
        std::cout << "\n";
        
        // Initialize configuration
        Config* config = Config::getInstance();
        if (!config) {
            UI::printError("Fatal Error: Failed to initialize configuration");
            return 1;
        }
        
        config->loadConfig();
        
        // Initialize database connection
        Database* db = Database::getInstance();
        if (!db) {
            UI::printError("Fatal Error: Failed to get database instance");
            return 1;
        }
        
        UI::printInfo("Connecting to database...");
        if (!db->connect(config->DB_HOST, config->DB_USER, config->DB_PASSWORD, 
                        config->DB_NAME, config->DB_PORT)) {
            UI::printError("Database connection failed!");
            UI::printWarning("Please ensure XAMPP MySQL is running and database is created.");
            UI::printTip("Run database/sanitized-demo-setup.sql in phpMyAdmin first.");
            return 1;
        }
        UI::printSuccess("Database connected successfully!");
        
        // Initialize logging system
        Logger::init("logs/system.log");
        Logger::logInfo("System", "Application started successfully");
        
        // Initialize authentication manager
        AuthManager authManager;
        
        // Persistent SalesModule to preserve cart across menu selections
        std::unique_ptr<SalesModule> persistentSalesModule;
        
        // Main application loop
        bool running = true;
        while (running) {
            try {
                if (!authManager.isLoggedIn()) {
                    displayMainMenu();
                    int choice = MenuHandlers::getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 1, 2);
                    
                    if (choice == 1) {
                        if (!handleLogin(authManager)) {
                            continue;
                        }
                        // Create persistent sales module after successful login
                        User* currentUser = authManager.getCurrentUser();
                        if (currentUser) {
                            persistentSalesModule = std::make_unique<SalesModule>(currentUser);
                            
                            // AUTO LOW STOCK ALERT ON LOGIN (like a proper system!)
                            InventoryManager invManager(currentUser);
                            auto lowStockProducts = invManager.getLowStockProducts();
                            
                            if (!lowStockProducts.empty()) {
                                Utils::clearScreen();
                                std::cout << "\n";
                                
                                // Centered and colored low stock alert
                                std::string leftPad = UI::getLeftPadding(60);
                                std::cout << leftPad << UI::COLOR_BRIGHT_RED << UI::COLOR_BOLD 
                                          << std::string(60, '=') << UI::COLOR_RESET << std::endl;
                                std::cout << leftPad << UI::COLOR_BRIGHT_RED << UI::COLOR_BOLD 
                                          << "  [!] LOW STOCK ALERT - IMMEDIATE ATTENTION REQUIRED" << UI::COLOR_RESET << std::endl;
                                std::cout << leftPad << UI::COLOR_BRIGHT_RED << UI::COLOR_BOLD 
                                          << std::string(60, '=') << UI::COLOR_RESET << std::endl;
                                
                                std::cout << leftPad << UI::COLOR_BRIGHT_YELLOW << "[*] " << lowStockProducts.size() 
                                          << " product(s) are running low on stock!" << UI::COLOR_RESET << std::endl;
                                std::cout << leftPad << UI::COLOR_BRIGHT_YELLOW << "[*] Please review and reorder inventory as needed." 
                                          << UI::COLOR_RESET << "\n" << std::endl;
                                
                                // Centered table header
                                std::cout << leftPad << UI::COLOR_BRIGHT_CYAN << std::left << std::setw(5) << "ID"
                                          << std::setw(30) << "Product Name"
                                          << std::setw(12) << "Stock"
                                          << std::setw(15) << "Reorder Level" << UI::COLOR_RESET << std::endl;
                                std::cout << leftPad << UI::COLOR_BRIGHT_CYAN << std::string(60, '-') << UI::COLOR_RESET << std::endl;
                                
                                int displayCount = 0;
                                for (const auto& product : lowStockProducts) {
                                    if (displayCount >= 10) break;  // Show max 10 products
                                    if (product) {
                                        // Alternate row colors
                                        std::string rowColor = (displayCount % 2 == 0) ? UI::COLOR_WHITE : UI::COLOR_BRIGHT_WHITE;
                                        std::cout << leftPad << rowColor << std::left << std::setw(5) << product->getProductId()
                                                  << std::setw(30) << product->getProductName().substr(0, 28)
                                                  << UI::COLOR_BRIGHT_RED << std::setw(12) << product->getStockQuantity() << UI::COLOR_RESET
                                                  << rowColor << std::setw(15) << product->getReorderLevel() << UI::COLOR_RESET << std::endl;
                                        displayCount++;
                                    }
                                }
                                
                                if (lowStockProducts.size() > 10) {
                                    std::cout << "\n" << leftPad << UI::COLOR_BRIGHT_MAGENTA << "[*] ..." << (lowStockProducts.size() - 10) 
                                              << " more products. Check Inventory Management for full list." << UI::COLOR_RESET << std::endl;
                                }
                                
                                std::cout << leftPad << UI::COLOR_BRIGHT_RED << std::string(60, '=') << UI::COLOR_RESET << std::endl;
                                UI::printCentered("\nPress Enter to continue to main menu...", UI::COLOR_BRIGHT_GREEN);
                                std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
                            }
                        }
                    } else if (choice == 2) {
                        Utils::clearScreen();
                        UI::printHeader("THANK YOU!", 60);
                        UI::printCentered("Thank you for using Designer Retail Management System!", UI::COLOR_BRIGHT_GREEN);
                        UI::printCentered("Have a great day!", UI::COLOR_BRIGHT_CYAN);
                        std::cout << "\n";
                        running = false;
                        continue;
                    }
                }
                
                if (!authManager.isLoggedIn()) {
                    continue;
                }
                
                // Check session timeout
                if (authManager.checkSessionTimeout()) {
                    persistentSalesModule.reset();  // Clear cart on session timeout
                    continue;
                }
                
                User* currentUser = authManager.getCurrentUser();
                if (!currentUser) {
                    persistentSalesModule.reset();  // Clear cart on logout
                    authManager.logout();
                    continue;
                }
                
                // Set global auth manager for timeout-aware input handling
                MenuHandlers::setAuthManager(&authManager);
                
                // Session management handled by checkSessionTimeout()
                
                // Display role-specific menu
                UserRole role = currentUser->getRoleEnum();
                
                switch (role) {
                    case UserRole::SUPERADMIN:
                        displaySuperadminMenu();
                        break;
                    case UserRole::ADMIN:
                        displayAdminMenu();
                        break;
                    case UserRole::STORE_MANAGER:
                        displayStoreManagerMenu();
                        break;
                    case UserRole::SALES_ASSOCIATE:
                        displaySalesAssociateMenu();
                        break;
                    default:
                        UI::printError("Error: Unknown user role");
                        authManager.logout();
                        continue;
                }
                
                // Get valid choice range based on role
                int maxChoice;
                if (role == UserRole::SUPERADMIN || role == UserRole::ADMIN) {
                    maxChoice = 8;
                } else if (role == UserRole::STORE_MANAGER) {
                    maxChoice = 7;
                } else { // SALES_ASSOCIATE
                    maxChoice = 5;
                }
                
                int choice = MenuHandlers::getIntInput(std::string(UI::getLeftPadding(30)) + UI::COLOR_BRIGHT_CYAN + "Enter your choice: " + UI::COLOR_RESET, 0, maxChoice);
                
                // Check for timeout (special return value -999)
                if (choice == -999 || !authManager.isLoggedIn()) {
                    persistentSalesModule.reset();  // Clear cart on timeout
                    continue;
                }
                
                // Update activity time on every menu interaction
                authManager.updateLastActivity();
                
                if (choice == 0) {
                    persistentSalesModule.reset();  // Clear cart on logout
                    authManager.logout();
                    Utils::clearScreen();
                    UI::printHeader("LOGGED OUT", 60);
                    UI::printSuccess("You have been logged out successfully!");
                    UI::printCentered("Your session has been terminated. Come back soon!", UI::COLOR_BRIGHT_CYAN);
                    std::cout << "\n";
                    Utils::pause();
                    continue;
                }
                
                // Initialize managers (SalesModule is persistent across menu selections)
                UserManager userManager(currentUser);
                CustomerManager customerManager(currentUser);
                InventoryManager invManager(currentUser);
                ReportingModule reportingModule(currentUser);
                
                // Ensure persistent sales module exists
                if (!persistentSalesModule) {
                    persistentSalesModule = std::make_unique<SalesModule>(currentUser);
                }
                
                // Handle menu choices based on role
                switch (choice) {
                    case 1: // User Management or Customer Management for Store Manager
                        if (role == UserRole::SALES_ASSOCIATE) {
                            MenuHandlers::handleSalesProcessing(*persistentSalesModule, currentUser, &authManager);
                        } else if (role == UserRole::STORE_MANAGER) {
                            MenuHandlers::handleCustomerManagement(customerManager, &authManager);
                        } else {
                            MenuHandlers::handleUserManagement(userManager, &authManager);
                        }
                        break;
                        
                    case 2: // Customer Management (Admin/Superadmin) or Inventory (Store Manager) or Products (Sales)
                        if (role == UserRole::SALES_ASSOCIATE) {
                            // View products only
                            auto products = invManager.getAllProducts();
                            invManager.displayProducts(products);
                            Utils::pause();
                            authManager.updateLastActivity();
                        } else if (role == UserRole::STORE_MANAGER) {
                            MenuHandlers::handleInventoryManagement(invManager, &authManager);
                        } else {
                            MenuHandlers::handleCustomerManagement(customerManager, &authManager);
                        }
                        break;
                        
                    case 3: // Inventory (Superadmin/Admin) or Sales Processing (Store Manager) or Check Customer (Sales Associate)
                        if (role == UserRole::SALES_ASSOCIATE) {
                            // Quick customer lookup for Sales Associates
                            Utils::clearScreen();
                            UI::printHeader("CHECK CUSTOMER INFO", 60);
                            
                            // Display all customers first for reference
                            UI::printSectionTitle("=== All Customers ===");
                            auto allCustomers = customerManager.getAllCustomers();
                            customerManager.displayCustomers(allCustomers);
                            std::cout << "\n";
                            
                            UI::printSectionTitle("=== Search Customer ===");
                            UI::printInfo("Search by name, phone, or email");
                            UI::printInfo("Enter search term to filter the list above, or press Enter to see all");
                            std::cout << std::string(UI::getLeftPadding(30)) << UI::COLOR_BRIGHT_YELLOW << "Enter customer name, phone, or email (or press Enter for all): " << UI::COLOR_RESET;
                            std::string searchTerm;
                            std::getline(std::cin, searchTerm);
                            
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
                            authManager.updateLastActivity();
                        } else if (role == UserRole::STORE_MANAGER) {
                            MenuHandlers::handleSalesProcessing(*persistentSalesModule, currentUser, &authManager);
                        } else {
                            MenuHandlers::handleInventoryManagement(invManager, &authManager);
                        }
                        break;
                        
                    case 4: // Sales (Superadmin/Admin) or Reports (Store Manager) or AI Features (Sales Associate)
                        if (role == UserRole::SALES_ASSOCIATE) {
                            MenuHandlers::handleAIFeatures(currentUser, &authManager);
                        } else if (role == UserRole::STORE_MANAGER) {
                            MenuHandlers::handleReporting(reportingModule, &authManager);
                        } else {
                            MenuHandlers::handleSalesProcessing(*persistentSalesModule, currentUser, &authManager);
                        }
                        break;
                        
                    case 5: // Reports (Superadmin/Admin) or Low Stock (Store Manager) or Change Password (Sales Associate)
                        if (role == UserRole::SALES_ASSOCIATE) {
                            MenuHandlers::handleChangePassword(userManager, currentUser);
                            authManager.updateLastActivity();
                        } else if (role == UserRole::STORE_MANAGER) {
                            invManager.displayLowStockAlerts();
                            Utils::pause();
                            authManager.updateLastActivity();
                        } else {
                            MenuHandlers::handleReporting(reportingModule, &authManager);
                        }
                        break;
                        
                    case 6: // Low Stock (Superadmin/Admin) or AI Features (Store Manager)
                        if (role == UserRole::STORE_MANAGER) {
                            MenuHandlers::handleAIFeatures(currentUser, &authManager);
                        } else if (role != UserRole::SALES_ASSOCIATE) {
                            invManager.displayLowStockAlerts();
                            Utils::pause();
                            authManager.updateLastActivity();
                        }
                        break;
                        
                    case 7: // AI Features (Superadmin/Admin) or Change Password (Manager)
                        if (role == UserRole::SUPERADMIN || role == UserRole::ADMIN) {
                            MenuHandlers::handleAIFeatures(currentUser, &authManager);
                        } else if (role == UserRole::STORE_MANAGER) {
                            MenuHandlers::handleChangePassword(userManager, currentUser);
                            authManager.updateLastActivity();
                        }
                        break;
                        
                    case 8: // Change My Password (Superadmin/Admin)
                        if (role == UserRole::SUPERADMIN || role == UserRole::ADMIN) {
                            MenuHandlers::handleChangePassword(userManager, currentUser);
                            authManager.updateLastActivity();
                        }
                        break;
                        
                    default:
                        UI::printWarning("Invalid choice. Please try again.");
                        Utils::pause();
                        break;
                }
                
            } catch (const std::bad_alloc& e) {
                UI::printError(std::string("Memory allocation error: ") + e.what());
                UI::printWarning("System may be low on memory. Please restart the application.");
                Utils::pause();
            } catch (const std::exception& e) {
                UI::printError(std::string("Error: ") + e.what());
                Utils::pause();
            } catch (...) {
                UI::printError("Unknown error occurred");
                Utils::pause();
            }
        }
        
        Logger::logInfo("System", "Application shutting down normally");
        Logger::close();
        return 0;
        
    } catch (const std::bad_alloc& e) {
        UI::printError(std::string("Fatal memory allocation error: ") + e.what());
        Logger::close();
        return 1;
    } catch (const std::exception& e) {
        UI::printError(std::string("Fatal error: ") + e.what());
        Logger::close();
        return 1;
    } catch (...) {
        UI::printError("Fatal unknown error occurred");
        Logger::close();
        return 1;
    }
}

void displayMainMenu() {
    Utils::clearScreen();
    UI::printHeader("DESIGNER RETAIL MANAGEMENT SYSTEM", UI::MENU_WIDTH);
    
    std::vector<std::string> options = {
        "1. " + UI::ICON_LOGIN + " Login",
        "2. " + UI::ICON_EXIT + " Exit"
    };
    
    UI::printMenuBox("", options);
}

void displaySuperadminMenu() {
    Utils::clearScreen();
    UI::printHeader("SUPERADMIN DASHBOARD", UI::MENU_WIDTH);
    
    std::vector<std::string> options = {
        "1. " + UI::ICON_USERS + " User Management",
        "2. " + UI::ICON_CUSTOMER + " Customer Management",
        "3. " + UI::ICON_INVENTORY + " Inventory Management",
        "4. " + UI::ICON_SALES + " Sales Processing",
        "5. " + UI::ICON_REPORTS + " Reports",
        "6. " + UI::ICON_ALERTS + " Low Stock Alerts",
        "7. " + UI::ICON_AI + " AI Features",
        "8. " + UI::ICON_PASSWORD + " Change My Password",
        "0. " + UI::ICON_LOGOUT + " Logout"
    };
    
    UI::printMenuBox("", options);
}

void displayAdminMenu() {
    Utils::clearScreen();
    UI::printHeader("ADMIN DASHBOARD", UI::MENU_WIDTH);
    
    std::vector<std::string> options = {
        "1. " + UI::ICON_USERS + " User Management",
        "2. " + UI::ICON_CUSTOMER + " Customer Management",
        "3. " + UI::ICON_INVENTORY + " Inventory Management",
        "4. " + UI::ICON_SALES + " Sales Processing",
        "5. " + UI::ICON_REPORTS + " Reports",
        "6. " + UI::ICON_ALERTS + " Low Stock Alerts",
        "7. " + UI::ICON_AI + " AI Features",
        "8. " + UI::ICON_PASSWORD + " Change My Password",
        "0. " + UI::ICON_LOGOUT + " Logout"
    };
    
    UI::printMenuBox("", options);
}

void displayStoreManagerMenu() {
    Utils::clearScreen();
    UI::printHeader("STORE MANAGER DASHBOARD", UI::MENU_WIDTH);
    
    std::vector<std::string> options = {
        "1. " + UI::ICON_CUSTOMER + " Customer Management",
        "2. " + UI::ICON_INVENTORY + " Inventory Management",
        "3. " + UI::ICON_SALES + " Sales Processing",
        "4. " + UI::ICON_REPORTS + " Reports",
        "5. " + UI::ICON_ALERTS + " Low Stock Alerts",
        "6. " + UI::ICON_AI + " AI Features",
        "7. " + UI::ICON_PASSWORD + " Change My Password",
        "0. " + UI::ICON_LOGOUT + " Logout"
    };
    
    UI::printMenuBox("", options);
}

void displaySalesAssociateMenu() {
    Utils::clearScreen();
    UI::printHeader("SALES ASSOCIATE DASHBOARD", UI::MENU_WIDTH);
    
    std::vector<std::string> options = {
        "1. " + UI::ICON_SALES + " Sales Processing",
        "2. " + UI::ICON_VIEW + " View Products",
        "3. " + UI::ICON_CUSTOMER + " Check Customer Points & Segment",
        "4. " + UI::ICON_AI + " AI Product Recommendations",
        "5. " + UI::ICON_PASSWORD + " Change My Password",
        "0. " + UI::ICON_LOGOUT + " Logout"
    };
    
    UI::printMenuBox("", options);
}

bool handleLogin(AuthManager& authManager) {
    try {
        std::cout << "\n";
        UI::printCentered("Please enter your credentials", UI::COLOR_BRIGHT_CYAN);
        std::cout << "\n" << std::string(UI::getLeftPadding(30)) << UI::COLOR_BRIGHT_YELLOW << "Username: " << UI::COLOR_RESET;
        std::string username;
        std::getline(std::cin, username);
        
        std::cout << std::string(UI::getLeftPadding(30)) << UI::COLOR_BRIGHT_YELLOW << "Password: " << UI::COLOR_RESET;
        std::string password = Utils::getPasswordInput();
        
        if (authManager.login(username, password)) {
            Utils::pause();
            return true;
        }
        
        Utils::pause();
        return false;
        
    } catch (const std::exception& e) {
        UI::printError(std::string("Login error: ") + e.what());
        Utils::pause();
        return false;
    } catch (...) {
        UI::printError("Unknown login error");
        Utils::pause();
        return false;
    }
}

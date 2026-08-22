#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <vector>
#include <chrono>

// Utility functions for validation, formatting, etc
namespace Utils {
    // Check if string is a valid number
    bool isValidNumber(const std::string& str);
    
    // Check if string is a valid integer
    bool isValidInteger(const std::string& str);
    
    // Check if string is a valid double within range
    bool isValidDouble(const std::string& str, double min = 0.0, double max = 999999.99);
    
    // Convert string to int safely (returns false if invalid)
    bool safeStringToInt(const std::string& str, int& result);
    
    // Convert string to double safely (returns false if invalid)
    bool safeStringToDouble(const std::string& str, double& result);
    
    // Check if email format is valid
    bool isValidEmail(const std::string& email);
    
    // Check if username is valid (3-50 alphanumeric + underscore)
    bool isValidUsername(const std::string& username);
    
    // Check if barcode format is valid
    bool isValidBarcode(const std::string& barcode);
    
    // Check if date is in YYYY-MM-DD format
    bool isValidDate(const std::string& date);
    
    // Check if coupon code format is valid (3-20 alphanumeric)
    bool isValidCouponCode(const std::string& code);
    
    // Check if phone number format is valid
    bool isValidPhoneNumber(const std::string& phone);
    
    // Check if string length is within range
    bool isValidLength(const std::string& str, int minLen, int maxLen);
    
    // Clean up input to prevent SQL injection
    std::string sanitizeInput(const std::string& input);
    
    // Remove whitespace from start and end
    std::string trim(const std::string& str);
    
    // Convert to uppercase
    std::string toUpperCase(const std::string& str);
    
    // Convert to lowercase
    std::string toLowerCase(const std::string& str);
    
    // Get today's date as YYYY-MM-DD
    std::string getCurrentDate();
    
    // Get current date and time as YYYY-MM-DD HH:MM:SS
    std::string getCurrentDateTime();
    
    // Format money amount
    std::string formatCurrency(double amount);
    
    // Format percentage
    std::string formatPercentage(double value);
    
    // Clear screen (works on Windows and Linux)
    void clearScreen();
    
    // Wait for user to press Enter
    void pause();
    
    // Get password input (hides characters)
    std::string getPasswordInput();
    
    // Split string by delimiter
    std::vector<std::string> split(const std::string& str, char delimiter);
    
    // Generate random string
    std::string generateRandomString(int length);
    
    // Get user's Downloads folder path (works on Windows, Linux, Mac)
    std::string getDownloadsFolder();
    
    // Generate unique filename by appending (2), (3), etc. if file exists
    // Example: "report.csv" -> "report(2).csv" -> "report(3).csv"
    std::string getUniqueFilename(const std::string& filepath);
    
    // Safe memory allocation (returns false if fails)
    template<typename T>
    bool safeAllocate(T*& ptr, size_t size) {
        try {
            ptr = new(std::nothrow) T[size];
            return ptr != nullptr;
        } catch (const std::bad_alloc&) {
            ptr = nullptr;
            return false;
        }
    }
    
    // Print table header
    void printTableHeader(const std::vector<std::string>& headers, 
                         const std::vector<int>& widths);
    
    // Print table row
    void printTableRow(const std::vector<std::string>& values, 
                      const std::vector<int>& widths);
    
    // Print separator line
    void printSeparator(const std::vector<int>& widths);
    
    // Format datetime for display
    std::string formatDateTime(const std::chrono::system_clock::time_point& timePoint);
}

// UI stuff - colors, formatting, etc

namespace UI {
    // ANSI color codes
    const std::string COLOR_RESET = "\033[0m";
    const std::string COLOR_BOLD = "\033[1m";
    const std::string COLOR_DIM = "\033[2m";
    
    // Foreground Colors
    const std::string COLOR_BLACK = "\033[30m";
    const std::string COLOR_RED = "\033[31m";
    const std::string COLOR_GREEN = "\033[32m";
    const std::string COLOR_YELLOW = "\033[33m";
    const std::string COLOR_BLUE = "\033[34m";
    const std::string COLOR_MAGENTA = "\033[35m";
    const std::string COLOR_CYAN = "\033[36m";
    const std::string COLOR_WHITE = "\033[37m";
    
    // Bright Colors
    const std::string COLOR_BRIGHT_BLACK = "\033[90m";
    const std::string COLOR_BRIGHT_RED = "\033[91m";
    const std::string COLOR_BRIGHT_GREEN = "\033[92m";
    const std::string COLOR_BRIGHT_YELLOW = "\033[93m";
    const std::string COLOR_BRIGHT_BLUE = "\033[94m";
    const std::string COLOR_BRIGHT_MAGENTA = "\033[95m";
    const std::string COLOR_BRIGHT_CYAN = "\033[96m";
    const std::string COLOR_BRIGHT_WHITE = "\033[97m";
    
    // Background Colors
    const std::string BG_BLACK = "\033[40m";
    const std::string BG_RED = "\033[41m";
    const std::string BG_GREEN = "\033[42m";
    const std::string BG_YELLOW = "\033[43m";
    const std::string BG_BLUE = "\033[44m";
    const std::string BG_MAGENTA = "\033[45m";
    const std::string BG_CYAN = "\033[46m";
    const std::string BG_WHITE = "\033[47m";
    
    // Box Drawing Characters - Simple ASCII
    const std::string BOX_TOP_LEFT = "+";
    const std::string BOX_TOP_RIGHT = "+";
    const std::string BOX_BOTTOM_LEFT = "+";
    const std::string BOX_BOTTOM_RIGHT = "+";
    const std::string BOX_HORIZONTAL = "=";
    const std::string BOX_VERTICAL = "|";
    const std::string BOX_VERTICAL_RIGHT = "+";
    const std::string BOX_VERTICAL_LEFT = "+";
    
    // Line Characters - Simple ASCII
    const std::string LINE_DOUBLE = "=";
    const std::string LINE_SINGLE = "-";
    const std::string LINE_HEAVY = "=";
    
    // Icons - Clear and understandable symbols
    const std::string ICON_SUCCESS = "[OK]";
    const std::string ICON_ERROR = "[X]";
    const std::string ICON_WARNING = "[!]";
    const std::string ICON_INFO = "[i]";
    const std::string ICON_TIP = "[*]";
    const std::string ICON_STAR = "[*]";
    
    // Menu Icons - Clear and relevant
    const std::string ICON_LOGIN = "->";      // Arrow indicates action/entry
    const std::string ICON_LOGOUT = "<-";     // Arrow indicates exit
    const std::string ICON_EXIT = "[X]";      // X for exit
    const std::string ICON_USERS = "[Users]"; // Clear text
    const std::string ICON_USER = "[User]";   // Clear text
    const std::string ICON_CUSTOMER = "[Customer]"; // Clear text
    const std::string ICON_INVENTORY = "[Inventory]"; // Clear text
    const std::string ICON_SALES = "[Sales]"; // Clear text
    const std::string ICON_REPORTS = "[Reports]"; // Clear text
    const std::string ICON_ALERTS = "[!]";    // Exclamation for alerts
    const std::string ICON_AI = "[AI]";       // AI label
    const std::string ICON_PASSWORD = "[Password]"; // Clear text
    const std::string ICON_SEARCH = "[Search]"; // Clear text
    const std::string ICON_VIEW = "[View]";    // Clear text
    const std::string ICON_CREATE = "[+]";     // Plus for create/add
    const std::string ICON_UPDATE = "[Edit]";  // Edit label
    const std::string ICON_DELETE = "[-]";    // Minus for delete
    const std::string ICON_CHART = "[Chart]";  // Clear text
    const std::string ICON_CLIPBOARD = "[History]"; // Clear text
    const std::string ICON_PACKAGE = "[Product]"; // Clear text
    
    // Standard Widths
    const int STANDARD_WIDTH = 80;
    const int WIDE_WIDTH = 120;
    const int MENU_WIDTH = 60;
    const int CONSOLE_WIDTH = 120;  // For centering calculations
    
    // Enable colors on Windows console
    void enableColors();
    
    // Print text centered on screen
    void printCentered(const std::string& text, const std::string& color = COLOR_RESET);
    
    // Calculate left padding to center text
    std::string getLeftPadding(int contentWidth);
    
    // Print header box
    void printHeader(const std::string& title, int width = STANDARD_WIDTH);
    
    // Print header that matches table width
    void printHeaderForTable(const std::string& title, const std::vector<int>& tableWidths);
    
    // Print section header
    void printSectionHeader(const std::string& title, const std::string& icon = "");
    
    // Print section title
    void printSectionTitle(const std::string& title);
    
    // Print separator line
    void printLine(char character = '=', int length = STANDARD_WIDTH);
    
    // Print double separator
    void printDoubleLine(int length = STANDARD_WIDTH);
    
    // Print menu in a box
    void printMenuBox(const std::string& title, const std::vector<std::string>& options);
    
    // Print success message (green)
    void printSuccess(const std::string& message);
    
    // Print error message (red)
    void printError(const std::string& message);
    
    // Print warning message (yellow)
    void printWarning(const std::string& message);
    
    // Print info message (blue)
    void printInfo(const std::string& message);
    
    // Print tip message (cyan)
    void printTip(const std::string& message);
    
    // Print boxed message
    void printBox(const std::string& title, const std::vector<std::string>& content, int width = MENU_WIDTH);
    
    // Print formatted table
    void printTable(const std::vector<std::string>& headers, 
                   const std::vector<std::vector<std::string>>& rows,
                   const std::vector<int>& widths);
    
    // Center text in given width
    std::string centerText(const std::string& text, int width);
    
    // Pad text on the right
    std::string padRight(const std::string& text, int width);
    
    // Pad text on the left
    std::string padLeft(const std::string& text, int width);
}

#endif // UTILS_H

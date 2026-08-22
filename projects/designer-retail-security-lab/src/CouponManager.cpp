#include "CouponManager.h"
#include "Utils.h"
#include <iostream>
#include <iomanip>

CouponManager::CouponManager(User* user) : db(nullptr), currentUser(user) {
    try {
        db = Database::getInstance();
        if (!db) {
            UI::printError("Failed to get database instance");
        }
    } catch (const std::exception& e) {
        std::cerr << "Error initializing CouponManager: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error initializing CouponManager" << std::endl;
    }
}

CouponManager::~CouponManager() {
}

bool CouponManager::couponCodeExists(const std::string& couponCode) {
    try {
        if (!db || !db->isConnected()) {
            return false;
        }
        
        std::string query = "SELECT coupon_id FROM coupons WHERE coupon_code = ?";
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        // Convert to uppercase for consistency
        std::string upperCode = Utils::toUpperCase(couponCode);
        pstmt->setString(1, upperCode);
        auto res = pstmt->executeQuery();
        
        return res && res->next();
        
    } catch (...) {
        return false;
    }
}

bool CouponManager::createCoupon(const std::string& couponCode,
                                 const std::string& description,
                                 const std::string& discountType,
                                 double discountValue,
                                 double minPurchase,
                                 double maxDiscount,
                                 const std::string& validFrom,
                                 const std::string& validUntil,
                                 int usageLimit) {
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Validate coupon code
        if (couponCode.empty()) {
            UI::printError("Coupon code cannot be empty");
            return false;
        }
        
        // Validate coupon code format (alphanumeric, 3-20 characters)
        if (!Utils::isValidCouponCode(couponCode)) {
            UI::printError("Invalid coupon code format");
            UI::printInfo("Coupon code must be 3-20 alphanumeric characters");
            UI::printTip("Example: SAVE10, WELCOME2025, VIP50");
            return false;
        }
        
        // Convert to uppercase for consistency
        std::string upperCode = Utils::toUpperCase(couponCode);
        
        // Check if coupon code already exists
        if (couponCodeExists(upperCode)) {
            UI::printError("Coupon code already exists");
            return false;
        }
        
        // Validate discount value
        if (discountValue <= 0) {
            UI::printError("Discount value must be greater than 0");
            return false;
        }
        
        // Validate dates
        if (!Utils::isValidDate(validFrom) || !Utils::isValidDate(validUntil)) {
            UI::printError("Invalid date format. Use YYYY-MM-DD.");
            return false;
        }
        if (validFrom > validUntil) {
            UI::printError("Valid until date must be after valid from date");
            return false;
        }
        
        // Validate discount type
        if (discountType != "PERCENTAGE" && discountType != "FIXED") {
            UI::printError("Invalid discount type. Must be PERCENTAGE or FIXED");
            return false;
        }
        
        // Validate percentage discount
        if (discountType == "PERCENTAGE" && discountValue > 100) {
            UI::printError("Percentage discount cannot exceed 100%");
            return false;
        }
        
        if (minPurchase < 0) {
            UI::printError("Minimum purchase cannot be negative");
            return false;
        }
        
        if (maxDiscount < 0) {
            UI::printError("Max discount cannot be negative");
            return false;
        }
        
        if (usageLimit < 0) {
            UI::printError("Usage limit cannot be negative");
            return false;
        }
        
        std::string query = 
            "INSERT INTO coupons (coupon_code, description, discount_type, discount_value, "
            "min_purchase, max_discount, valid_from, valid_until, usage_limit, is_active) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, TRUE)";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare statement");
            return false;
        }
        
        // Use upperCode already declared above
        pstmt->setString(1, upperCode);
        pstmt->setString(2, description);
        pstmt->setString(3, discountType);
        pstmt->setDouble(4, discountValue);
        pstmt->setDouble(5, minPurchase);
        
        if (maxDiscount > 0) {
            pstmt->setDouble(6, maxDiscount);
        } else {
            pstmt->setNull(6, sql::DataType::DECIMAL);
        }
        
        pstmt->setString(7, validFrom);
        pstmt->setString(8, validUntil);
        
        if (usageLimit > 0) {
            pstmt->setInt(9, usageLimit);
        } else {
            pstmt->setNull(9, sql::DataType::INTEGER);
        }
        
        pstmt->executeUpdate();
        
        // Log activity
        if (currentUser) {
            std::string logQuery = 
                "INSERT INTO activity_logs (user_id, username, activity_type, description, success) "
                "VALUES (?, ?, 'CREATE_COUPON', ?, TRUE)";
            auto logStmt = db->prepareStatement(logQuery);
            logStmt->setInt(1, currentUser->getUserId());
            logStmt->setString(2, currentUser->getUsername());
            logStmt->setString(3, "Created coupon: " + couponCode);
            logStmt->executeUpdate();
        }
        
        UI::printSuccess("Coupon created successfully!");
        return true;
        
    } catch (sql::SQLException& e) {
        UI::printError("Database error: " + std::string(e.what()));
        return false;
    } catch (...) {
        UI::printError("Error creating coupon");
        return false;
    }
}

void CouponManager::viewCoupons() {
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return;
        }
        
        std::string query = 
            "SELECT coupon_id, coupon_code, description, discount_type, discount_value, "
            "min_purchase, max_discount, valid_from, valid_until, usage_limit, times_used, is_active, created_at "
            "FROM coupons ORDER BY coupon_id ASC";
        
        auto res = db->executeQuery(query);
        
        if (!res) {
            UI::printError("Failed to fetch coupons");
            return;
        }
        
        std::vector<std::string> headers = {"ID", "Code", "Description", "Type", "Value", 
                                           "Min Purchase", "Max Discount", "Valid From", 
                                           "Valid Until", "Limit", "Used", "Status"};
        std::vector<int> widths = {6, 15, 30, 12, 10, 12, 12, 12, 12, 8, 8, 10};
        
        UI::printHeaderForTable("ALL COUPONS", widths);
        UI::printCentered("Generated: " + Utils::getCurrentDateTime());
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        int count = 0;
        while (res->next()) {
            count++;
            std::string status = res->getBoolean("is_active") ? "Active" : "Inactive";
            std::string usageLimit = res->isNull("usage_limit") ? "Unlimited" : std::to_string(res->getInt("usage_limit"));
            
            std::vector<std::string> row = {
                std::to_string(res->getInt("coupon_id")),
                res->getString("coupon_code"),
                res->getString("description").substr(0, 28),
                res->getString("discount_type"),
                res->getString("discount_type") == "PERCENTAGE" ? 
                    std::to_string((int)res->getDouble("discount_value")) + "%" :
                    Utils::formatCurrency(res->getDouble("discount_value")),
                Utils::formatCurrency(res->getDouble("min_purchase")),
                res->isNull("max_discount") ? "N/A" : Utils::formatCurrency(res->getDouble("max_discount")),
                res->getString("valid_from"),
                res->getString("valid_until"),
                usageLimit,
                std::to_string(res->getInt("times_used")),
                status
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        UI::printCentered("Total Coupons: " + std::to_string(count));
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Error viewing coupons" << std::endl;
    }
}

void CouponManager::viewActiveCoupons() {
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return;
        }
        
        std::string currentDate = Utils::getCurrentDate();
        
        std::string query = 
            "SELECT coupon_id, coupon_code, description, discount_type, discount_value, "
            "min_purchase, max_discount, valid_from, valid_until, usage_limit, times_used "
            "FROM coupons "
            "WHERE is_active = TRUE "
            "AND ? BETWEEN valid_from AND valid_until "
            "AND (usage_limit IS NULL OR times_used < usage_limit) "
            "ORDER BY coupon_id ASC";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare statement");
            return;
        }
        
        pstmt->setString(1, currentDate);
        auto res = pstmt->executeQuery();
        
        std::vector<std::string> headers = {"ID", "Code", "Description", "Type", "Value", 
                                           "Min Purchase", "Max Discount", "Valid Until", "Remaining"};
        std::vector<int> widths = {6, 15, 30, 12, 10, 12, 12, 12, 10};
        
        UI::printHeaderForTable("ACTIVE COUPONS", widths);
        UI::printCentered("Current Date: " + currentDate);
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        int count = 0;
        while (res->next()) {
            count++;
            int usageLimit = res->isNull("usage_limit") ? -1 : res->getInt("usage_limit");
            int timesUsed = res->getInt("times_used");
            std::string remaining = usageLimit == -1 ? "Unlimited" : std::to_string(usageLimit - timesUsed);
            
            std::vector<std::string> row = {
                std::to_string(res->getInt("coupon_id")),
                res->getString("coupon_code"),
                res->getString("description").substr(0, 28),
                res->getString("discount_type"),
                res->getString("discount_type") == "PERCENTAGE" ? 
                    std::to_string((int)res->getDouble("discount_value")) + "%" :
                    Utils::formatCurrency(res->getDouble("discount_value")),
                Utils::formatCurrency(res->getDouble("min_purchase")),
                res->isNull("max_discount") ? "N/A" : Utils::formatCurrency(res->getDouble("max_discount")),
                res->getString("valid_until"),
                remaining
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        if (count == 0) {
            UI::printCentered("No active coupons available");
        } else {
            UI::printCentered("Total Active Coupons: " + std::to_string(count));
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Error viewing active coupons" << std::endl;
    }
}




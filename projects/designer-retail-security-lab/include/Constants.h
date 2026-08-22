#pragma once

// Business Constants for Designer Retail Management System
// Centralized constants to avoid magic numbers and improve maintainability

namespace BusinessConstants {
    // ============================================
    // PRODUCT LIMITS
    // ============================================
    const double MAX_PRODUCT_PRICE = 999999.99;  // Maximum price for any product
    const double MIN_PRODUCT_PRICE = 0.01;       // Minimum price for any product
    const int MAX_QUANTITY_PER_ITEM = 10000;     // Maximum quantity per cart item
    
    // ============================================
    // DISPLAY & PAGINATION LIMITS
    // ============================================
    const int MAX_PRODUCTS_DISPLAY = 1000;        // Maximum products to load at once
    const int MAX_SEARCH_RESULTS = 100;           // Maximum search results to display
    const int MAX_TRANSACTIONS_DISPLAY = 50;      // Maximum transactions to show
    
    // ============================================
    // LOYALTY & BUSINESS RULES
    // ============================================
    const double LOYALTY_POINTS_RATIO = 10.0;     // Dollars per loyalty point ($10 = 1 point)
    const int MIN_UNITS_THRESHOLD = 5;            // Minimum units sold to not be underperforming
    const double MIN_REVENUE_THRESHOLD = 1000.0;  // Minimum revenue to not be underperforming
    
    // ============================================
    // CALCULATION CONSTANTS
    // ============================================
    const double PERCENTAGE_DIVISOR = 100.0;      // For converting percentages
    const double MIN_PERCENTAGE = 0.0;            // Minimum percentage value
    const double MAX_PERCENTAGE = 100.0;          // Maximum percentage value
    
    // ============================================
    // ANALYTICS & REPORTING
    // ============================================
    const int ANALYTICS_DAYS_RANGE = 30;          // Default days for analytics reports
    const int FORECAST_CONFIDENCE_EXCELLENT_DAYS = 60;  // Days of data for excellent confidence
    const int FORECAST_CONFIDENCE_GOOD_DAYS = 30;       // Days of data for good confidence
    const int FORECAST_CONFIDENCE_MODERATE_DAYS = 15;   // Days of data for moderate confidence
    
    // ============================================
    // PDF EXPORT CONSTANTS
    // ============================================
    const double PDF_MARGIN = 100.0;              // Page margin for PDF exports
    const double PDF_LEFT_PADDING = 50.0;         // Left padding for PDF content
    const double PDF_ROW_HEIGHT = 20.0;           // Row height for PDF tables
    
    // ============================================
    // VALIDATION LIMITS
    // ============================================
    const int MIN_USERNAME_LENGTH = 3;            // Minimum username length
    const int MAX_USERNAME_LENGTH = 50;           // Maximum username length
    const int MIN_PASSWORD_LENGTH = 8;            // Minimum password length
    const int MIN_NAME_LENGTH = 1;                // Minimum name length
    const int MAX_NAME_LENGTH = 100;              // Maximum name/description length
    const int MAX_PRODUCT_NAME_LENGTH = 200;      // Maximum product name length
}


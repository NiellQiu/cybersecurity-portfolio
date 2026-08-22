#include "ReportingModule.h"
#include "Utils.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <regex>
#include <algorithm>
#include <numeric>
#include <cmath>

// Define M_PI if not defined (Windows/MSVC doesn't define it by default)
#ifndef M_PI
    #define M_PI 3.14159265358979323846
#endif

// Cairo-backed PDF export is optional. Keep the application buildable when
// Cairo is not installed and enable the feature only when both headers exist.
#if defined(__has_include)
    #if __has_include(<cairo/cairo.h>) && __has_include(<cairo/cairo-pdf.h>)
        #if defined(_MSC_VER)
            #pragma warning(push)
            #pragma warning(disable: 26812)  // External Cairo enum warning
        #endif
        #include <cairo/cairo.h>
        #include <cairo/cairo-pdf.h>
        #if defined(_MSC_VER)
            #pragma warning(pop)
        #endif
        #define CAIRO_AVAILABLE 1
    #else
        #define CAIRO_AVAILABLE 0
    #endif
#else
    #define CAIRO_AVAILABLE 0
#endif

ReportingModule::ReportingModule(User* user) : db(nullptr), currentUser(user) {
    try {
        db = Database::getInstance();
        if (!db) {
            UI::printError("Failed to get database instance");
        }
    } catch (const std::exception& e) {
        std::cerr << "Error initializing ReportingModule: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error initializing ReportingModule" << std::endl;
    }
}

ReportingModule::~ReportingModule() {
}

bool ReportingModule::validateDateFormat(const std::string& date) {
    return Utils::isValidDate(date);
}

bool ReportingModule::validateDateRange(const std::string& startDate, const std::string& endDate) {
    try {
        if (!validateDateFormat(startDate) || !validateDateFormat(endDate)) {
            UI::printError("Invalid date format. Use YYYY-MM-DD");
            return false;
        }
        
        if (startDate > endDate) {
            UI::printError("Start date must be before end date");
            return false;
        }
        
        return true;
    } catch (...) {
        return false;
    }
}

bool ReportingModule::generateSalesSummary(const std::string& startDate, 
                                          const std::string& endDate) {
    try {
        if (!hasReportPermission()) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (!validateDateRange(startDate, endDate)) {
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        std::string query = "SELECT "
                          "DATE(created_at) as sale_date, "
                          "COUNT(*) as total_sales, "
                          "SUM(total_amount) as total_revenue, "
                          "SUM(discount_amount) as total_discounts, "
                          "SUM(tax_amount) as total_tax, "
                          "AVG(total_amount) as avg_sale "
                          "FROM sales "
                          "WHERE DATE(created_at) BETWEEN ? AND ? "
                          "AND sale_status = 'COMPLETED' "
                          "GROUP BY DATE(created_at) "
                          "ORDER BY DATE(created_at)";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setString(1, startDate);
        pstmt->setString(2, endDate);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        std::vector<std::string> headers = {"Date", "Sales Count", "Total Revenue", "Discounts", "Tax", "Avg Sale"};
        std::vector<int> widths = {12, 12, 15, 12, 12, 12};
        
        UI::printHeaderForTable("SALES SUMMARY REPORT", widths);
        UI::printCentered("Period: " + startDate + " to " + endDate);
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        double grandTotal = 0.0;
        double totalDiscounts = 0.0;
        double totalTax = 0.0;
        int totalSalesCount = 0;
        std::vector<double> revenues; // For statistical analysis
        
        while (res && res->next()) {
            double revenue = res->getDouble("total_revenue");
            double discounts = res->getDouble("total_discounts");
            double tax = res->getDouble("total_tax");
            int salesCount = res->getInt("total_sales");
            
            revenues.push_back(revenue);
            totalSalesCount += salesCount;
            grandTotal += revenue;
            totalDiscounts += discounts;
            totalTax += tax;
            
            std::vector<std::string> row = {
                res->getString("sale_date"),
                std::to_string(salesCount),
                Utils::formatCurrency(revenue),
                Utils::formatCurrency(discounts),
                Utils::formatCurrency(tax),
                Utils::formatCurrency(res->getDouble("avg_sale"))
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        UI::printSectionTitle("=== SUMMARY ===");
        UI::printCentered("Total Sales Count: " + std::to_string(totalSalesCount));
        UI::printCentered("Total Revenue: " + Utils::formatCurrency(grandTotal));
        UI::printCentered("Total Discounts: " + Utils::formatCurrency(totalDiscounts));
        UI::printCentered("Total Tax: " + Utils::formatCurrency(totalTax));
        if (totalSalesCount > 0) {
            UI::printCentered("Average Sale Value: " + Utils::formatCurrency(grandTotal / totalSalesCount));
        }
        
        // Calculate and show stats
        if (!revenues.empty()) {
            printStatisticalSummary(revenues, "Daily Revenue");
        }
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error generating sales summary" << std::endl;
        return false;
    }
}

bool ReportingModule::generateInventoryReport() {
    try {
        if (!hasReportPermission()) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        std::string query = "SELECT "
                          "p.product_id, "
                          "p.barcode, "
                          "p.product_name, "
                          "c.category_name, "
                          "p.price, "
                          "p.cost, "
                          "p.stock_quantity, "
                          "p.reorder_level, "
                          "(p.price * p.stock_quantity) as inventory_value, "
                          "CASE WHEN p.price > 0 THEN ((p.price - p.cost) / p.price * 100) ELSE 0 END as profit_margin "
                          "FROM products p "
                          "LEFT JOIN categories c ON p.category_id = c.category_id "
                          "WHERE p.is_active = TRUE "
                          "ORDER BY p.product_name";
        
        auto res = db->executeQuery(query);
        
        if (!res) {
            return false;
        }
        
        std::vector<std::string> headers = {"ID", "Barcode", "Product", "Category", 
                                           "Price", "Stock", "Value", "Margin%"};
        std::vector<int> widths = {6, 15, 25, 15, 10, 8, 12, 10};
        
        UI::printHeaderForTable("INVENTORY STATUS REPORT", widths);
        UI::printCentered("Generated: " + Utils::getCurrentDateTime());
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        double totalValue = 0.0;
        int totalProducts = 0;
        
        while (res && res->next()) {
            totalProducts++;
            double invValue = res->getDouble("inventory_value");
            totalValue += invValue;
            
            std::vector<std::string> row = {
                std::to_string(res->getInt("product_id")),
                res->getString("barcode"),
                res->getString("product_name"),
                res->getString("category_name"),
                Utils::formatCurrency(res->getDouble("price")),
                std::to_string(res->getInt("stock_quantity")),
                Utils::formatCurrency(invValue),
                Utils::formatPercentage(res->getDouble("profit_margin"))
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        UI::printCentered("Total Products: " + std::to_string(totalProducts));
        UI::printCentered("Total Inventory Value: " + Utils::formatCurrency(totalValue));
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error generating inventory report" << std::endl;
        return false;
    }
}

bool ReportingModule::generateLowStockReport() {
    try {
        if (!hasReportPermission()) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        std::string query = "SELECT * FROM low_stock_products";
        
        auto res = db->executeQuery(query);
        
        if (!res) {
            return false;
        }
        
        std::vector<std::string> headers = {"ID", "Barcode", "Product", "Category", 
                                           "Stock", "Reorder", "Supplier"};
        std::vector<int> widths = {6, 15, 25, 15, 8, 8, 20};
        
        UI::printHeaderForTable("LOW STOCK ALERT REPORT", widths);
        UI::printCentered("Generated: " + Utils::getCurrentDateTime());
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        int count = 0;
        while (res && res->next()) {
            count++;
            std::vector<std::string> row = {
                std::to_string(res->getInt("product_id")),
                res->getString("barcode"),
                res->getString("product_name"),
                res->getString("category_name"),
                std::to_string(res->getInt("stock_quantity")),
                std::to_string(res->getInt("reorder_level")),
                res->getString("supplier")
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        
        if (count == 0) {
            UI::printCentered("No low stock items found.");
        } else {
            UI::printCentered("Total Low Stock Items: " + std::to_string(count));
        }
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error generating low stock report" << std::endl;
        return false;
    }
}

bool ReportingModule::generateEmployeePerformanceReport(const std::string& startDate,
                                                       const std::string& endDate) {
    try {
        if (!hasReportPermission()) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (!validateDateRange(startDate, endDate)) {
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        std::string query = "SELECT "
                          "u.user_id, "
                          "u.username, "
                          "u.full_name, "
                          "u.role, "
                          "COUNT(s.sale_id) as total_sales, "
                          "COALESCE(SUM(s.total_amount), 0) as total_revenue, "
                          "COALESCE(AVG(s.total_amount), 0) as avg_sale_value "
                          "FROM users u "
                          "LEFT JOIN sales s ON u.user_id = s.user_id "
                          "  AND DATE(s.created_at) BETWEEN ? AND ? "
                          "  AND s.sale_status = 'COMPLETED' "
                          "WHERE u.role IN ('Sales Associate', 'Store Manager', 'Admin', 'Superadmin') "
                          "GROUP BY u.user_id, u.username, u.full_name, u.role "
                          "ORDER BY total_revenue DESC";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setString(1, startDate);
        pstmt->setString(2, endDate);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        std::vector<std::string> headers = {"ID", "Name", "Role", "Sales", "Revenue", "Avg Sale"};
        std::vector<int> widths = {6, 25, 18, 8, 12, 12};
        
        UI::printHeaderForTable("EMPLOYEE PERFORMANCE REPORT", widths);
        UI::printCentered("Period: " + startDate + " to " + endDate);
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        std::vector<double> revenues; // For statistical analysis
        
        while (res && res->next()) {
            double revenue = res->getDouble("total_revenue");
            double avgSale = res->getDouble("avg_sale_value");
            int salesCount = res->getInt("total_sales");
            
            // Only add to statistical analysis if employee has sales
            if (salesCount > 0 && revenue > 0) {
                revenues.push_back(revenue);
            }
            
            std::vector<std::string> row = {
                std::to_string(res->getInt("user_id")),
                res->getString("full_name"),
                res->getString("role"),
                std::to_string(salesCount),
                Utils::formatCurrency(revenue),
                salesCount > 0 ? Utils::formatCurrency(avgSale) : "N/A"
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        
        // Calculate and show stats
        if (!revenues.empty()) {
            printStatisticalSummary(revenues, "Employee Revenue");
        }
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error generating employee performance report" << std::endl;
        return false;
    }
}

bool ReportingModule::generateDailySalesReport(const std::string& date) {
    try {
        if (!hasReportPermission()) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (!validateDateFormat(date)) {
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        std::string query = "SELECT "
                          "sale_number, "
                          "s.created_at, "
                          "u.full_name as cashier, "
                          "subtotal, "
                          "discount_amount, "
                          "tax_amount, "
                          "total_amount, "
                          "payment_method "
                          "FROM sales s "
                          "JOIN users u ON s.user_id = u.user_id "
                          "WHERE DATE(s.created_at) = ? "
                          "AND s.sale_status = 'COMPLETED' "
                          "ORDER BY s.created_at";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setString(1, date);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        std::vector<std::string> headers = {"Sale#", "Time", "Cashier", "Subtotal", 
                                           "Discount", "Tax", "Total", "Payment"};
        std::vector<int> widths = {18, 10, 20, 10, 10, 10, 10, 10};
        
        UI::printHeaderForTable("DAILY SALES REPORT", widths);
        UI::printCentered("Date: " + date);
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        double totalRevenue = 0.0;
        int totalSales = 0;
        
        while (res && res->next()) {
            totalSales++;
            double total = res->getDouble("total_amount");
            totalRevenue += total;
            
            std::string timestamp = res->getString("created_at");
            std::string time = timestamp.length() >= 19 ? timestamp.substr(11, 8) : timestamp;
            
            std::vector<std::string> row = {
                res->getString("sale_number"),
                time,
                res->getString("cashier"),
                Utils::formatCurrency(res->getDouble("subtotal")),
                Utils::formatCurrency(res->getDouble("discount_amount")),
                Utils::formatCurrency(res->getDouble("tax_amount")),
                Utils::formatCurrency(total),
                res->getString("payment_method")
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        UI::printCentered("Total Sales: " + std::to_string(totalSales));
        UI::printCentered("Total Revenue: " + Utils::formatCurrency(totalRevenue));
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error generating daily sales report" << std::endl;
        return false;
    }
}

bool ReportingModule::generateMonthlySalesReport(int month, int year) {
    try {
        if (!this->hasReportPermission()) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (month < 1 || month > 12 || year < 2000 || year > 2100) {
            UI::printError("Invalid month or year");
            return false;
        }
        
        if (!this->db || !this->db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        std::string query = "SELECT "
                          "DAY(created_at) as day, "
                          "COUNT(*) as total_sales, "
                          "SUM(total_amount) as daily_revenue "
                          "FROM sales "
                          "WHERE MONTH(created_at) = ? AND YEAR(created_at) = ? "
                          "AND sale_status = 'COMPLETED' "
                          "GROUP BY DAY(created_at) "
                          "ORDER BY DAY(created_at)";
        
        auto pstmt = this->db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setInt(1, month);
        pstmt->setInt(2, year);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        std::vector<std::string> headers = {"Day", "Sales Count", "Revenue"};
        std::vector<int> widths = {10, 15, 15};
        
        UI::printHeaderForTable("MONTHLY SALES REPORT", widths);
        UI::printCentered("Month: " + std::to_string(month) + "/" + std::to_string(year));
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        double monthlyTotal = 0.0;
        int totalSalesCount = 0;
        std::vector<double> revenues; // For statistical analysis
        
        while (res && res->next()) {
            int salesCount = res->getInt("total_sales");
            double revenue = res->getDouble("daily_revenue");
            
            revenues.push_back(revenue);
            totalSalesCount += salesCount;
            monthlyTotal += revenue;
            
            std::vector<std::string> row = {
                std::to_string(res->getInt("day")),
                std::to_string(salesCount),
                Utils::formatCurrency(revenue)
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        UI::printCentered("Total Sales: " + std::to_string(totalSalesCount));
        UI::printCentered("Monthly Revenue: " + Utils::formatCurrency(monthlyTotal));
        
        // Calculate and show stats
        if (!revenues.empty()) {
            this->printStatisticalSummary(revenues, "Daily Revenue");
        }
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error generating monthly sales report" << std::endl;
        return false;
    }
}

bool ReportingModule::generateProductPerformanceReport(const std::string& startDate,
                                                      const std::string& endDate) {
    try {
        if (!hasReportPermission()) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (!validateDateRange(startDate, endDate)) {
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        std::string query = "SELECT "
                          "p.product_id, "
                          "p.product_name, "
                          "c.category_name, "
                          "SUM(si.quantity) as total_sold, "
                          "SUM(si.total) as total_revenue "
                          "FROM sale_items si "
                          "JOIN sales s ON si.sale_id = s.sale_id "
                          "JOIN products p ON si.product_id = p.product_id "
                          "LEFT JOIN categories c ON p.category_id = c.category_id "
                          "WHERE DATE(s.created_at) BETWEEN ? AND ? "
                          "AND s.sale_status = 'COMPLETED' "
                          "GROUP BY p.product_id, p.product_name, c.category_name "
                          "ORDER BY total_revenue DESC "
                          "LIMIT 50";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setString(1, startDate);
        pstmt->setString(2, endDate);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        std::vector<std::string> headers = {"Rank", "Product", "Category", "Units Sold", "Revenue"};
        std::vector<int> widths = {6, 30, 15, 12, 15};
        
        UI::printHeaderForTable("PRODUCT PERFORMANCE REPORT", widths);
        UI::printCentered("Period: " + startDate + " to " + endDate);
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        int rank = 0;
        std::vector<double> revenues; // For statistical analysis
        
        while (res && res->next()) {
            rank++;
            double revenue = res->getDouble("total_revenue");
            revenues.push_back(revenue);
            
            std::vector<std::string> row = {
                std::to_string(rank),
                res->getString("product_name"),
                res->getString("category_name"),
                std::to_string(res->getInt("total_sold")),
                Utils::formatCurrency(revenue)
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        
        if (rank == 0) {
            UI::printWarning("No sales found for this period.");
        } else {
            // Calculate and show stats
            printStatisticalSummary(revenues, "Product Revenue");
        }
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error generating product performance report" << std::endl;
        return false;
    }
}

bool ReportingModule::exportToCSV(const std::string& query, const std::string& filename) {
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        auto res = db->executeQuery(query);
        
        if (!res) {
            UI::printError("Query execution failed");
            return false;
        }
        
        // Auto-save to Downloads folder
        std::string downloadsPath = Utils::getDownloadsFolder();
        std::string fullPath = downloadsPath + filename;
        
        std::ofstream file(fullPath);
        if (!file.is_open()) {
            UI::printError("Cannot create file: " + fullPath);
            return false;
        }
        
        // Write headers
        sql::ResultSetMetaData* metaData = res->getMetaData();
        int columnCount = metaData->getColumnCount();
        
        for (int i = 1; i <= columnCount; ++i) {
            file << metaData->getColumnName(i);
            if (i < columnCount) file << ",";
        }
        file << "\n";
        
        // Write data
        while (res && res->next()) {
            for (int i = 1; i <= columnCount; ++i) {
                file << res->getString(i);
                if (i < columnCount) file << ",";
            }
            file << "\n";
        }
        
        file.close();
        
        UI::printSuccess("Report exported to: " + fullPath);
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (const std::exception& e) {
        std::cerr << "Error exporting to CSV: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Unknown error exporting to CSV" << std::endl;
        return false;
    }
}

bool ReportingModule::exportToCSV(const std::string& query, const std::vector<std::string>& headers, 
                                   const std::string& filename, bool formatCurrency) {
    try {
        if (!this->db || !this->db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        auto res = this->db->executeQuery(query);
        
        if (!res) {
            UI::printError("Query execution failed");
            return false;
        }
        
        // Auto-save to Downloads folder
        std::string downloadsPath = Utils::getDownloadsFolder();
        std::string fullPath = downloadsPath + filename;
        
        // Generate unique filename if file already exists
        fullPath = Utils::getUniqueFilename(fullPath);
        
        std::ofstream file(fullPath);
        if (!file.is_open()) {
            UI::printError("Cannot create file: " + fullPath);
            return false;
        }
        
        // Write custom headers
        for (size_t i = 0; i < headers.size(); ++i) {
            file << headers[i];
            if (i < headers.size() - 1) file << ",";
        }
        file << "\n";
        
        // Write data with proper formatting
        sql::ResultSetMetaData* metaData = res->getMetaData();
        int columnCount = metaData->getColumnCount();
        
        // Validate header count matches column count
        if (static_cast<int>(headers.size()) != columnCount) {
            UI::printError("CSV Export Error: Header count (" + std::to_string(headers.size()) + 
                          ") doesn't match column count (" + std::to_string(columnCount) + ")");
            file.close();
            return false;
        }
        
        while (res && res->next()) {
            for (int i = 1; i <= columnCount; ++i) {
                std::string value;
                std::string columnName = metaData->getColumnName(i);
                std::string columnType = metaData->getColumnTypeName(i);
                
                // Format currency columns
                if (formatCurrency && (columnName.find("revenue") != std::string::npos || 
                                      columnName.find("amount") != std::string::npos ||
                                      columnName.find("price") != std::string::npos ||
                                      columnName.find("total") != std::string::npos ||
                                      columnName.find("avg") != std::string::npos ||
                                      columnName.find("discount") != std::string::npos ||
                                      columnName.find("tax") != std::string::npos)) {
                    try {
                        double numValue = res->getDouble(i);
                        value = Utils::formatCurrency(numValue);
                        // Remove currency symbols for CSV (keep just numbers)
                        // Or keep with $ symbol - let's keep it clean
                        std::ostringstream oss;
                        oss << std::fixed << std::setprecision(2) << numValue;
                        value = oss.str();
                    } catch (...) {
                        value = res->getString(i);
                    }
                } else {
                    value = res->getString(i);
                }
                
                // Escape commas, quotes, and newlines in CSV
                if (value.find(',') != std::string::npos || value.find('"') != std::string::npos || value.find('\n') != std::string::npos) {
                    // Replace quotes with double quotes (CSV standard)
                    std::string escaped = value;
                    size_t pos = 0;
                    while ((pos = escaped.find('"', pos)) != std::string::npos) {
                        escaped.replace(pos, 1, "\"\"");
                        pos += 2;
                    }
                    value = "\"" + escaped + "\"";
                }
                
                file << value;
                if (i < columnCount) file << ",";
            }
            file << "\n";
        }
        
        file.close();
        
        UI::printSuccess("Report exported to: " + fullPath);
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (const std::exception& e) {
        std::cerr << "Error exporting to CSV: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Unknown error exporting to CSV" << std::endl;
        return false;
    }
}

bool ReportingModule::exportToText(const std::string& content, const std::string& filename) {
    try {
        // Auto-save to Downloads folder
        std::string downloadsPath = Utils::getDownloadsFolder();
        std::string fullPath = downloadsPath + filename;
        
        // Generate unique filename if file already exists
        fullPath = Utils::getUniqueFilename(fullPath);
        
        std::ofstream file(fullPath);
        if (!file.is_open()) {
            UI::printError("Cannot create file: " + fullPath);
            return false;
        }
        
        file << content;
        file.close();
        
        UI::printSuccess("Report exported to: " + fullPath);
        return true;
        
    } catch (const std::exception& e) {
        std::cerr << "Error exporting to text: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Unknown error exporting to text" << std::endl;
        return false;
    }
}

bool ReportingModule::exportToPDF(const std::string& query, const std::vector<std::string>& headers,
                                   const std::string& filename, const std::string& title, bool formatCurrency,
                                   const std::string& dateRange) {
#if CAIRO_AVAILABLE
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        auto res = db->executeQuery(query);
        if (!res) {
            UI::printError("Query execution failed");
            return false;
        }
        
        // Auto-save to Downloads folder
        std::string downloadsPath = Utils::getDownloadsFolder();
        std::string fullPath = downloadsPath + filename;
        // Get unique filename by checking the full path
        std::string uniqueFullPath = Utils::getUniqueFilename(fullPath);
        // Extract just the filename part for display
        std::string uniqueFilename = uniqueFullPath.substr(downloadsPath.length());
        fullPath = uniqueFullPath; // Use the unique full path
        
        // Convert backslashes to forward slashes for Cairo (works on Windows too)
        std::string cairoPath = fullPath;
        std::replace(cairoPath.begin(), cairoPath.end(), '\\', '/');
        
        // Create PDF surface (A4 size: 595x842 points, 72 DPI)
        const double pageWidth = 595.0;
        const double pageHeight = 842.0;
        cairo_surface_t* surface = cairo_pdf_surface_create(cairoPath.c_str(), pageWidth, pageHeight);
        
        if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
            cairo_status_t status = cairo_surface_status(surface);
            std::string errorMsg = "Failed to create PDF file: " + fullPath;
            errorMsg += " (Cairo error: " + std::string(cairo_status_to_string(status)) + ")";
            UI::printError(errorMsg);
            if (surface) {
                cairo_surface_destroy(surface);
            }
            return false;
        }
        
        cairo_t* cr = cairo_create(surface);
        CairoContext* cr_context = reinterpret_cast<CairoContext*>(cr);
        
        // Set up fonts and colors
        cairo_select_font_face(cr, "Arial", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 18);
        cairo_set_source_rgb(cr, 0.0, 0.0, 0.5); // Dark blue for title
        
        // Draw title
        double yPos = 50.0;
        cairo_text_extents_t extents;
        cairo_text_extents(cr, title.c_str(), &extents);
        cairo_move_to(cr, (pageWidth - extents.width) / 2, yPos);
        cairo_show_text(cr, title.c_str());
        
        // Draw date range if provided
        if (!dateRange.empty()) {
            yPos += 30.0;
            cairo_set_font_size(cr, 11);
            cairo_set_source_rgb(cr, 0.2, 0.2, 0.6); // Darker blue for date range
            cairo_text_extents(cr, dateRange.c_str(), &extents);
            cairo_move_to(cr, (pageWidth - extents.width) / 2, yPos);
            cairo_show_text(cr, dateRange.c_str());
        }
        
        // Draw generation date/time
        yPos += 25.0;
        cairo_set_font_size(cr, 10);
        cairo_set_source_rgb(cr, 0.3, 0.3, 0.3); // Gray
        std::string dateStr = "Generated: " + Utils::getCurrentDateTime();
        cairo_text_extents(cr, dateStr.c_str(), &extents);
        cairo_move_to(cr, (pageWidth - extents.width) / 2, yPos);
        cairo_show_text(cr, dateStr.c_str());
        
        // Draw line separator
        yPos += 20.0;
        cairo_set_line_width(cr, 1.0);
        cairo_set_source_rgb(cr, 0.5, 0.5, 0.5);
        cairo_move_to(cr, 50, yPos);
        cairo_line_to(cr, pageWidth - 50, yPos);
        cairo_stroke(cr);
        
        // Table setup
        yPos += 30.0;
        const double cellPadding = 5.0;
        const double headerHeight = 25.0;
        const double rowHeight = 20.0;
        const double tableWidth = pageWidth - 100.0;
        const int columnCount = static_cast<int>(headers.size());
        const double cellWidth = tableWidth / columnCount;
        
        // Draw table headers
        cairo_set_font_size(cr, 11);
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0); // White text
        cairo_rectangle(cr, 50, yPos, tableWidth, headerHeight);
        cairo_set_source_rgb(cr, 0.2, 0.4, 0.6); // Blue background
        cairo_fill(cr);
        
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0); // White text
        double xPos = 50 + cellPadding;
        for (size_t i = 0; i < headers.size(); ++i) {
            std::string headerText = headers[i];
            
            // Truncate header if too long to fit cell
            cairo_text_extents_t headerExtents;
            cairo_text_extents(cr, headerText.c_str(), &headerExtents);
            double maxHeaderWidth = cellWidth - (cellPadding * 2);
            
            if (headerExtents.width > maxHeaderWidth) {
                // Find truncation point
                int len = static_cast<int>(headerText.length());
                int low = 0, high = len;
                std::string truncated = headerText;
                
                while (low < high) {
                    int mid = (low + high + 1) / 2;
                    truncated = headerText.substr(0, mid);
                    cairo_text_extents(cr, truncated.c_str(), &headerExtents);
                    if (headerExtents.width <= maxHeaderWidth) {
                        low = mid;
                    } else {
                        high = mid - 1;
                    }
                }
                
                if (static_cast<size_t>(low) < len && low > 3) {
                    headerText = headerText.substr(0, static_cast<size_t>(low) - 3) + "...";
                } else {
                    headerText = headerText.substr(0, static_cast<size_t>(low));
                }
            }
            
            // Clip header to cell
            cairo_save(cr);
            cairo_rectangle(cr, xPos - cellPadding, yPos, cellWidth, headerHeight);
            cairo_clip(cr);
            
            cairo_move_to(cr, xPos, yPos + 17);
            cairo_show_text(cr, headerText.c_str());
            
            cairo_restore(cr);
            xPos += cellWidth;
        }
        
        yPos += headerHeight;
        
        // Draw table rows
        cairo_set_font_size(cr, 9);
        cairo_set_source_rgb(cr, 0.0, 0.0, 0.0); // Black text
        int rowNum = 0;
        
        while (res && res->next()) {
            // Alternate row colors
            if (rowNum % 2 == 0) {
                cairo_rectangle(cr, 50, yPos, tableWidth, rowHeight);
                cairo_set_source_rgb(cr, 0.95, 0.95, 0.95); // Light gray
                cairo_fill(cr);
                cairo_set_source_rgb(cr, 0.0, 0.0, 0.0); // Black text
            }
            
            // Check if we need a new page
            if (yPos + rowHeight > pageHeight - 50) {
                cairo_show_page(cr); // Start new page
                yPos = 50;
                
                // Redraw headers on new page (with truncation)
                cairo_set_source_rgb(cr, 0.2, 0.4, 0.6);
                cairo_rectangle(cr, 50, yPos, tableWidth, headerHeight);
                cairo_fill(cr);
                cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
                xPos = 50 + cellPadding;
                for (size_t i = 0; i < headers.size(); ++i) {
                    std::string headerText = headers[i];
                    
                    // Truncate header if too long
                    cairo_text_extents_t headerExtents;
                    cairo_text_extents(cr, headerText.c_str(), &headerExtents);
                    double maxHeaderWidth = cellWidth - (cellPadding * 2);
                    
                    if (headerExtents.width > maxHeaderWidth) {
                        int len = static_cast<int>(headerText.length());
                        int low = 0, high = len;
                        std::string truncated = headerText;
                        
                        while (low < high) {
                            int mid = (low + high + 1) / 2;
                            truncated = headerText.substr(0, mid);
                            cairo_text_extents(cr, truncated.c_str(), &headerExtents);
                            if (headerExtents.width <= maxHeaderWidth) {
                                low = mid;
                            } else {
                                high = mid - 1;
                            }
                        }
                        
                        if (low < len && low > 3) {
                            headerText = headerText.substr(0, low - 3) + "...";
                        } else {
                            headerText = headerText.substr(0, low);
                        }
                    }
                    
                    // Clip header to cell
                    cairo_save(cr);
                    cairo_rectangle(cr, xPos - cellPadding, yPos, cellWidth, headerHeight);
                    cairo_clip(cr);
                    
                    cairo_move_to(cr, xPos, yPos + 17);
                    cairo_show_text(cr, headerText.c_str());
                    
                    cairo_restore(cr);
                    xPos += cellWidth;
                }
                yPos += headerHeight;
                cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
            }
            
            // Draw cell borders
            cairo_set_line_width(cr, 0.5);
            cairo_set_source_rgb(cr, 0.7, 0.7, 0.7);
            cairo_rectangle(cr, 50, yPos, tableWidth, rowHeight);
            cairo_stroke(cr);
            
            // Draw cell content
            xPos = 50 + cellPadding;
            sql::ResultSetMetaData* metaData = res->getMetaData();
            
            // Pre-check for total_sales column (for avg_sale N/A logic)
            int totalSalesColIndex = -1;
            for (int j = 1; j <= columnCount; ++j) {
                std::string colName = metaData->getColumnName(j);
                std::string colNameLower = colName;
                std::transform(colNameLower.begin(), colNameLower.end(), colNameLower.begin(), ::tolower);
                if (colNameLower.find("total_sales") != std::string::npos || 
                    (colNameLower.find("sales") != std::string::npos && colNameLower.find("total") != std::string::npos)) {
                    totalSalesColIndex = j;
                    break;
                }
            }
            
            for (int i = 1; i <= columnCount; ++i) {
                std::string value;
                std::string columnName = metaData->getColumnName(i);
                
                // Use header name if column name is empty (MySQL doesn't return aliases properly)
                std::string effectiveName = columnName;
                if (effectiveName.empty() && static_cast<size_t>(i) <= headers.size()) {
                    effectiveName = headers[static_cast<size_t>(i) - 1]; // headers is 0-based, columns are 1-based
                }
                
                // Format currency columns (check both lowercase and case-insensitive)
                std::string columnNameLower = effectiveName;
                std::transform(columnNameLower.begin(), columnNameLower.end(), columnNameLower.begin(), ::tolower);
                
                // Check if column is a count/quantity column (same as Sales Count in Monthly Sales Report)
                if (columnNameLower == "total_sales" || columnNameLower == "units_sold" || 
                    columnNameLower == "total_sold" || columnNameLower == "quantity" ||
                    columnNameLower == "sales_count" || columnNameLower == "units sold" || 
                    columnNameLower == "sales count") {
                    
                    // Display as integer with no currency formatting (same as Sales Count)
                    try {
                        if (res->isNull(i)) {
                            value = "0";
                        } else {
                            double numValue = res->getDouble(i);
                            value = std::to_string(static_cast<int>(numValue));
                        }
                    } catch (...) {
                        value = res->getString(i);
                    }
                    
                    // Write value to PDF
                    cairo_text_extents_t textExtents;
                    cairo_text_extents(cr, value.c_str(), &textExtents);
                    double maxWidth = cellWidth - (cellPadding * 2);
                    
                    if (textExtents.width > maxWidth) {
                        std::string truncated = value;
                        int len = static_cast<int>(value.length());
                        for (int j = len - 1; j > 0; --j) {
                            truncated = value.substr(0, j) + "...";
                            cairo_text_extents(cr, truncated.c_str(), &textExtents);
                            if (textExtents.width <= maxWidth) {
                                value = truncated;
                                break;
                            }
                        }
                    }
                    
                    cairo_save(cr);
                    cairo_rectangle(cr, xPos - cellPadding, yPos, cellWidth, rowHeight);
                    cairo_clip(cr);
                    cairo_move_to(cr, xPos, yPos + 14);
                    cairo_show_text(cr, value.c_str());
                    cairo_restore(cr);
                    
                    xPos += cellWidth;
                    continue;
                }
                
                // Check if this column should be formatted as currency
                // Note: "margin", "sold", "units", "quantity", "count" are excluded as they're not currency
                bool shouldFormatAsCurrency = formatCurrency && (
                    columnNameLower.find("revenue") != std::string::npos || 
                    columnNameLower.find("amount") != std::string::npos ||
                    columnNameLower.find("price") != std::string::npos ||
                    (columnNameLower.find("total") != std::string::npos && 
                     columnNameLower.find("sold") == std::string::npos && 
                     columnNameLower.find("units") == std::string::npos &&
                     columnNameLower.find("quantity") == std::string::npos &&
                     columnNameLower.find("count") == std::string::npos) ||
                    columnNameLower.find("avg") != std::string::npos ||
                    columnNameLower.find("discount") != std::string::npos ||
                    columnNameLower.find("tax") != std::string::npos ||
                    (columnNameLower.find("value") != std::string::npos &&
                     columnNameLower.find("units") == std::string::npos)
                ) && columnNameLower.find("margin") == std::string::npos && // Exclude margin (it's a percentage)
                   columnNameLower.find("sold") == std::string::npos && // Exclude sold (it's a count)
                   columnNameLower.find("units") == std::string::npos && // Exclude units (it's a count)
                   columnNameLower.find("quantity") == std::string::npos && // Exclude quantity (it's a count)
                   columnNameLower.find("count") == std::string::npos; // Exclude count (it's a count)
                
                if (shouldFormatAsCurrency) {
                    try {
                        // Check if this is avg_sale and employee has no sales
                        bool isAvgSale = columnNameLower.find("avg") != std::string::npos;
                        bool hasNoSales = false;
                        
                        if (isAvgSale && totalSalesColIndex > 0) {
                            try {
                                // Get sales count - check both NULL and 0
                                if (res->isNull(totalSalesColIndex)) {
                                    hasNoSales = true;
                                } else {
                                    int salesCount = res->getInt(totalSalesColIndex);
                                    hasNoSales = (salesCount == 0);
                                }
                            } catch (...) {
                                // If can't get sales count, check if value is 0
                                try {
                                    double numValue = res->getDouble(i);
                                    hasNoSales = (numValue == 0.0);
                                } catch (...) {
                                    // If all else fails, proceed normally
                                }
                            }
                        }
                        
                        if (hasNoSales && isAvgSale) {
                            value = "N/A";
                        } else {
                            // Check if value is NULL first
                            if (res->isNull(i)) {
                                value = "N/A";
                            } else {
                                // Always use getDouble to ensure decimal precision
                                double numValue = res->getDouble(i);
                                // Double-check: if avg_sale is 0 and we haven't checked sales count, show N/A
                                if (isAvgSale && numValue == 0.0 && totalSalesColIndex <= 0) {
                                    value = "N/A";
                                } else {
                                    value = Utils::formatCurrency(numValue);
                                }
                            }
                        }
                    } catch (...) {
                        // If getDouble fails, try getString
                        try {
                            std::string strValue = res->getString(i);
                            if (strValue.empty() || strValue == "NULL") {
                                value = "N/A";
                            } else {
                                // Try to parse as double and format
                                // Remove any whitespace first
                                strValue.erase(std::remove_if(strValue.begin(), strValue.end(), ::isspace), strValue.end());
                                double numValue = std::stod(strValue);
                                value = Utils::formatCurrency(numValue);
                            }
                        } catch (...) {
                            // If parsing fails, check if it looks like a number string
                            std::string strValue = res->getString(i);
                            // Try to clean and parse again
                            try {
                                strValue.erase(std::remove_if(strValue.begin(), strValue.end(), ::isspace), strValue.end());
                                double numValue = std::stod(strValue);
                                value = Utils::formatCurrency(numValue);
                            } catch (...) {
                                value = strValue; // Last resort: use raw string
                            }
                        }
                    }
                } else {
                    // Check if column is numeric type - format it even if not explicitly currency
                    try {
                        sql::ResultSetMetaData* metaData = res->getMetaData();
                        int colType = metaData->getColumnType(i);
                        std::string colName = metaData->getColumnName(i);
                        std::string colNameLower = colName;
                        std::transform(colNameLower.begin(), colNameLower.end(), colNameLower.begin(), ::tolower);
                        
                        // Focus on revenue and avg_sale columns specifically (as user mentioned these are the only ones with many zeros)
                        // Also check numeric types (DOUBLE, DECIMAL) BUT exclude sold/units/quantity/count columns
                        // Exclude columns that are counts, not currency values
                        bool isCountColumn = (colNameLower.find("sold") != std::string::npos ||
                                             colNameLower.find("units") != std::string::npos ||
                                             colNameLower.find("quantity") != std::string::npos ||
                                             colNameLower.find("count") != std::string::npos);
                        
                        if (!isCountColumn && 
                            (((colType == sql::DataType::DOUBLE || colType == sql::DataType::DECIMAL)) ||
                             colNameLower.find("revenue") != std::string::npos ||
                             (colNameLower.find("avg") != std::string::npos && colNameLower.find("sale") != std::string::npos) ||
                             colNameLower == "avg_sale")) {
                            // Try to parse as double and format
                            try {
                                if (res->isNull(i)) {
                                    value = "N/A";
                                } else {
                                    double numValue = res->getDouble(i);
                                    value = Utils::formatCurrency(numValue);
                                }
                            } catch (...) {
                                // If getDouble fails, try getString and parse
                                try {
                                    std::string strValue = res->getString(i);
                                    strValue.erase(std::remove_if(strValue.begin(), strValue.end(), ::isspace), strValue.end());
                                    if (!strValue.empty() && strValue != "NULL") {
                                        double numValue = std::stod(strValue);
                                        value = Utils::formatCurrency(numValue);
                                    } else {
                                        value = "N/A";
                                    }
                                } catch (...) {
                                    value = res->getString(i); // Fallback to raw string
                                }
                            }
                        } else if (isCountColumn || colType == sql::DataType::INTEGER || colType == sql::DataType::BIGINT) {
                            // For count/integer columns, display as integer (no decimals, no currency symbol)
                            try {
                                if (res->isNull(i)) {
                                    value = "N/A";
                                } else {
                                    // SUM() can return DECIMAL, so use getDouble and convert to int
                                    double numValue = res->getDouble(i);
                                    value = std::to_string(static_cast<int>(numValue));
                                }
                            } catch (...) {
                                // If getDouble fails, try getInt, then getString
                                try {
                                    int intValue = res->getInt(i);
                                    value = std::to_string(intValue);
                                } catch (...) {
                                    value = res->getString(i);
                                }
                            }
                        } else {
                            value = res->getString(i);
                        }
                    } catch (...) {
                        value = res->getString(i); // Fallback to raw string on error
                    }
                }
                
                // Calculate text width and truncate if necessary to fit cell
                cairo_text_extents_t textExtents;
                cairo_text_extents(cr, value.c_str(), &textExtents);
                double maxWidth = cellWidth - (cellPadding * 2);
                
                // If text is too wide, truncate it intelligently
                if (textExtents.width > maxWidth) {
                    // Binary search for the right truncation point
                    int len = static_cast<int>(value.length());
                    int low = 0, high = len;
                    std::string truncated = value;
                    
                    while (low < high) {
                        int mid = (low + high + 1) / 2;
                        truncated = value.substr(0, mid);
                        cairo_text_extents(cr, truncated.c_str(), &textExtents);
                        if (textExtents.width <= maxWidth) {
                            low = mid;
                        } else {
                            high = mid - 1;
                        }
                    }
                    
                    if (low < len) {
                        // Truncate and add ellipsis if there's room
                        truncated = value.substr(0, low);
                        if (low > 3) {
                            truncated = truncated.substr(0, truncated.length() - 3) + "...";
                        }
                        value = truncated;
                    }
                }
                
                // Clip to cell boundaries
                cairo_save(cr);
                cairo_rectangle(cr, xPos - cellPadding, yPos, cellWidth, rowHeight);
                cairo_clip(cr);
                
                cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
                cairo_move_to(cr, xPos, yPos + 14);
                cairo_show_text(cr, value.c_str());
                
                cairo_restore(cr);
                xPos += cellWidth;
            }
            
            yPos += rowHeight;
            rowNum++;
        }
        
        // Add charts based on report type (need to re-execute query for chart data)
        yPos += 50.0; // Increased space before charts to prevent label overlap with table
        auto chartRes = db->executeQuery(query);
        if (chartRes) {
            addChartsToPDF(cr_context, chartRes.get(), title, headers, yPos, pageWidth, pageHeight);
        }
        
        // Cleanup
        cairo_destroy(cr);
        cairo_surface_destroy(surface);
        
        UI::printSuccess("PDF report exported to: " + fullPath);
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (const std::exception& e) {
        std::cerr << "Error exporting to PDF: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Unknown error exporting to PDF" << std::endl;
        return false;
    }
#else
    UI::printError("PDF export not available. Cairo library not found.");
    UI::printInfo("Please install Cairo or use CSV/Text export instead.");
    return false;
#endif
}

#if CAIRO_AVAILABLE
void ReportingModule::drawPieChart(CairoContext* cr_ptr, double centerX, double centerY, double radius,
                                    const std::vector<double>& values, const std::vector<std::string>& labels,
                                    const std::string& chartTitle) {
    if (values.empty()) return;
    cairo_t* cr = reinterpret_cast<cairo_t*>(cr_ptr);
    
    // Draw chart title above the pie chart (higher up to avoid overlap with table)
    cairo_set_font_size(cr, 14);
    cairo_set_source_rgb(cr, 0.0, 0.0, 0.5);
    cairo_text_extents_t titleExtents;
    cairo_text_extents(cr, chartTitle.c_str(), &titleExtents);
    // Position title much higher (radius + 90) to leave room for labels and prevent overlap with table
    double titleY = centerY - radius - 90;
    cairo_move_to(cr, centerX - titleExtents.width / 2, titleY);
    cairo_show_text(cr, chartTitle.c_str());
    
    // Calculate total
    double total = 0.0;
    for (double v : values) {
        total += v;
    }
    if (total == 0.0) return;
    
    // Color palette
    double colors[][3] = {
        {0.2, 0.4, 0.8}, {0.8, 0.2, 0.2}, {0.2, 0.8, 0.4}, {0.8, 0.6, 0.2},
        {0.6, 0.2, 0.8}, {0.2, 0.8, 0.8}, {0.8, 0.4, 0.6}, {0.4, 0.6, 0.8}
    };
    
    // First pass: Draw all slices
    std::vector<double> labelAngles;
    std::vector<double> labelDistances;
    std::vector<std::string> processedLabels;
    std::vector<std::string> percentStrings;
    
    double startAngle = 0.0;
    for (size_t i = 0; i < values.size() && i < 8; ++i) {
        double sliceAngle = (values[i] / total) * 2.0 * M_PI;
        
        // Draw slice
        cairo_set_source_rgb(cr, colors[i % 8][0], colors[i % 8][1], colors[i % 8][2]);
        cairo_move_to(cr, centerX, centerY);
        cairo_arc(cr, centerX, centerY, radius, startAngle, startAngle + sliceAngle);
        cairo_line_to(cr, centerX, centerY);
        cairo_close_path(cr);
        cairo_fill(cr);
        
        // Draw border
        cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
        cairo_set_line_width(cr, 1.0);
        cairo_move_to(cr, centerX, centerY);
        cairo_arc(cr, centerX, centerY, radius, startAngle, startAngle + sliceAngle);
        cairo_line_to(cr, centerX, centerY);
        cairo_close_path(cr);
        cairo_stroke(cr);
        
        // Prepare label data
        double labelAngle = startAngle + sliceAngle / 2.0;
        labelAngles.push_back(labelAngle);
        
        // Process label text
        std::string label = labels[i];
        cairo_set_font_size(cr, 9);
        cairo_text_extents_t extents;
        cairo_text_extents(cr, label.c_str(), &extents);
        double maxLabelWidth = 70.0; // Maximum width for label
        
        if (extents.width > maxLabelWidth) {
            // Try to find a good break point (space or dash)
            size_t breakPos = label.length();
            for (size_t pos = static_cast<size_t>(label.length() * 0.6); pos < label.length(); ++pos) {
                if (label[pos] == ' ' || label[pos] == '-' || label[pos] == '_') {
                    breakPos = pos;
                    break;
                }
            }
            if (breakPos < label.length()) {
                label = label.substr(0, breakPos);
            } else {
                // Force truncate if no break point found
                int maxChars = static_cast<int>(maxLabelWidth / 5.0);
                label = label.substr(0, maxChars);
            }
        }
        processedLabels.push_back(label);
        
        // Calculate percentage
        double percent = (values[i] / total) * 100.0;
        std::string percentStr = std::to_string(static_cast<int>(percent * 10) / 10.0);
        if (percentStr.find('.') != std::string::npos) {
            while (percentStr.back() == '0') {
                percentStr.pop_back();
            }
            if (percentStr.back() == '.') {
                percentStr.pop_back();
            }
        }
        percentStr += "%";
        percentStrings.push_back(percentStr);
        
        // Initial label distance
        labelDistances.push_back(radius + 30);
        
        startAngle += sliceAngle;
    }
    
    // Second pass: Adjust label positions to avoid overlaps using vertical staggering
    cairo_set_font_size(cr, 9);
    const double minLabelSpacing = 35.0; // Increased minimum spacing
    const double maxLabelDistance = radius + 120.0; // Increased maximum distance
    const double minAngleSeparation = 0.2; // Minimum angular separation in radians (about 11.5 degrees)
    
    // Group labels by angle to stagger them vertically
    std::vector<int> labelGroups(labelAngles.size(), 0);
    int currentGroup = 0;
    
    for (size_t i = 0; i < labelAngles.size(); ++i) {
        bool foundGroup = false;
        for (size_t j = 0; j < i; ++j) {
            double angleDiff = fabs(labelAngles[i] - labelAngles[j]);
            if (angleDiff > M_PI) angleDiff = 2 * M_PI - angleDiff;
            
            if (angleDiff < minAngleSeparation) {
                labelGroups[i] = labelGroups[j];
                foundGroup = true;
                break;
            }
        }
        if (!foundGroup) {
            labelGroups[i] = currentGroup++;
        }
    }
    
    for (size_t i = 0; i < labelAngles.size(); ++i) {
        double baseDistance = radius + 30;
        double verticalOffset = 0.0;
        
        // Check if this is a 0% slice - these need more spacing
        bool isZeroPercent = (percentStrings[i] == "0%");
        if (isZeroPercent) {
            baseDistance = radius + 55; // Start further out for 0% slices
        }
        
        // Stagger labels vertically based on their group
        int groupSize = 0;
        for (size_t j = 0; j < i; ++j) {
            if (labelGroups[j] == labelGroups[i]) {
                groupSize++;
            }
        }
        // Alternate vertical offset for labels in the same group
        // Use larger offset to prevent overlap with table above
        verticalOffset = (groupSize % 2 == 0) ? 0 : 35.0; // Increased stagger for better separation
        
        double currentDistance = baseDistance;
        bool adjusted = false;
        
        // Get title position to prevent labels from going above it
        double titleY = centerY - radius - 90; // Same as title position in drawPieChart
        double minLabelY = titleY - 20; // Minimum Y position for labels (above title)
        
        // Check for overlaps with previous labels and ensure labels don't go above chart title
        for (int attempts = 0; attempts < 20; ++attempts) {
            double labelX = centerX + currentDistance * cos(labelAngles[i]);
            double labelY = centerY + currentDistance * sin(labelAngles[i]) + verticalOffset;
            
            // Ensure label doesn't go above the minimum Y position (above title)
            if (labelY < minLabelY) {
                // Push label down if it would overlap with title area
                labelY = minLabelY + 10;
            }
            
            // Get label dimensions
            cairo_text_extents_t labelExtents, percentExtents;
            cairo_text_extents(cr, processedLabels[i].c_str(), &labelExtents);
            cairo_text_extents(cr, percentStrings[i].c_str(), &percentExtents);
            
            double labelTop = labelY - labelExtents.height - 7;
            double labelBottom = labelY + percentExtents.height + 10;
            
            // Check if label would overlap with title area
            if (labelBottom > titleY - 5) {
                // Label too close to title, push it further down
                labelY = titleY - 15;
                labelTop = labelY - labelExtents.height - 7;
                labelBottom = labelY + percentExtents.height + 10;
            }
            
            bool hasOverlap = false;
            
            // Check overlap with all previous labels
            for (size_t j = 0; j < i; ++j) {
                double prevLabelX = centerX + labelDistances[j] * cos(labelAngles[j]);
                double prevLabelY = centerY + labelDistances[j] * sin(labelAngles[j]);
                
                // Apply vertical offset if in same group
                int prevGroupSize = 0;
                for (size_t k = 0; k < j; ++k) {
                    if (labelGroups[k] == labelGroups[j]) {
                        prevGroupSize++;
                    }
                }
                double prevVerticalOffset = (prevGroupSize % 2 == 0) ? 0 : 35.0;
                prevLabelY += prevVerticalOffset;
                
                cairo_text_extents_t prevLabelExtents, prevPercentExtents;
                cairo_text_extents(cr, processedLabels[j].c_str(), &prevLabelExtents);
                cairo_text_extents(cr, percentStrings[j].c_str(), &prevPercentExtents);
                
                double prevLabelTop = prevLabelY - prevLabelExtents.height - 7;
                double prevLabelBottom = prevLabelY + prevPercentExtents.height + 10;
                
                // Check if labels overlap (bounding box check)
                double distance = sqrt(pow(labelX - prevLabelX, 2) + pow(labelY - prevLabelY, 2));
                double minDistance = std::max(labelExtents.width, prevLabelExtents.width) / 2 + minLabelSpacing;
                
                // Check vertical overlap
                bool verticalOverlap = !(labelBottom < prevLabelTop || labelTop > prevLabelBottom);
                bool horizontalOverlap = distance < minDistance;
                
                if (verticalOverlap && horizontalOverlap) {
                    hasOverlap = true;
                    break;
                }
            }
            
            if (!hasOverlap || currentDistance >= maxLabelDistance) {
                labelDistances[i] = currentDistance;
                adjusted = true;
                break;
            }
            
            // Increase distance more aggressively for 0% slices
            currentDistance += (isZeroPercent ? 18.0 : 12.0);
        }
        
        if (!adjusted) {
            labelDistances[i] = baseDistance; // Fallback to base distance
        }
    }
    
    // Third pass: Draw labels at adjusted positions with vertical staggering
    cairo_set_font_size(cr, 9);
    cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
    
    for (size_t i = 0; i < labelAngles.size(); ++i) {
        double labelX = centerX + labelDistances[i] * cos(labelAngles[i]);
        double baseLabelY = centerY + labelDistances[i] * sin(labelAngles[i]);
        
        // Apply same vertical offset as in collision detection
        int groupSize = 0;
        for (size_t j = 0; j < i; ++j) {
            if (labelGroups[j] == labelGroups[i]) {
                groupSize++;
            }
        }
        double verticalOffset = (groupSize % 2 == 0) ? 0 : 35.0;
        double labelY = baseLabelY + verticalOffset;
        
        // Draw label text (centered horizontally, above)
        cairo_text_extents_t labelExtents;
        cairo_text_extents(cr, processedLabels[i].c_str(), &labelExtents);
        double labelTextY = labelY - 7; // Position label text above center point
        cairo_move_to(cr, labelX - labelExtents.width / 2, labelTextY);
        cairo_show_text(cr, processedLabels[i].c_str());
        
        // Draw percentage below label (on separate line)
        cairo_text_extents_t percentExtents;
        cairo_text_extents(cr, percentStrings[i].c_str(), &percentExtents);
        double percentTextY = labelY + 10; // Position percentage below center point (separate line)
        cairo_move_to(cr, labelX - percentExtents.width / 2, percentTextY);
        cairo_show_text(cr, percentStrings[i].c_str());
    }
}

void ReportingModule::drawBarChart(CairoContext* cr_ptr, double x, double y, double width, double height,
                                    const std::vector<double>& values, const std::vector<std::string>& labels,
                                    const std::string& chartTitle) {
    if (values.empty()) return;
    cairo_t* cr = reinterpret_cast<cairo_t*>(cr_ptr);
    
    // Find max value for scaling
    double maxVal = *std::max_element(values.begin(), values.end());
    if (maxVal == 0.0) return;
    
    // Draw title
    cairo_set_font_size(cr, 12);
    cairo_set_source_rgb(cr, 0.0, 0.0, 0.5);
    cairo_text_extents_t extents;
    cairo_text_extents(cr, chartTitle.c_str(), &extents);
    cairo_move_to(cr, x + (width - extents.width) / 2, y - 10);
    cairo_show_text(cr, chartTitle.c_str());
    
    // Chart area
    double chartX = x + 40;
    double chartY = y;
    double chartWidth = width - 80;
    double chartHeight = height - 40;
    double barWidth = chartWidth / values.size();
    
    // Draw bars
    for (size_t i = 0; i < values.size(); ++i) {
        double barHeight = (values[i] / maxVal) * chartHeight;
        double barX = chartX + i * barWidth + barWidth * 0.1;
        double barY = chartY + chartHeight - barHeight;
        
        // Bar color (gradient)
        cairo_pattern_t* pattern = cairo_pattern_create_linear(barX, barY, barX, barY + barHeight);
        cairo_pattern_add_color_stop_rgb(pattern, 0.0, 0.2, 0.4, 0.8);
        cairo_pattern_add_color_stop_rgb(pattern, 1.0, 0.1, 0.2, 0.6);
        cairo_set_source(cr, pattern);
        cairo_rectangle(cr, barX, barY, barWidth * 0.8, barHeight);
        cairo_fill(cr);
        cairo_pattern_destroy(pattern);
        
        // Bar border
        cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
        cairo_set_line_width(cr, 0.5);
        cairo_rectangle(cr, barX, barY, barWidth * 0.8, barHeight);
        cairo_stroke(cr);
        
        // Label
        cairo_set_font_size(cr, 7);
        std::string label = labels[i].length() > 8 ? labels[i].substr(0, 5) + "..." : labels[i];
        cairo_text_extents(cr, label.c_str(), &extents);
        cairo_move_to(cr, barX + (barWidth * 0.8 - extents.width) / 2, chartY + chartHeight + 12);
        cairo_show_text(cr, label.c_str());
    }
    
    // Y-axis labels
    cairo_set_font_size(cr, 8);
    cairo_set_source_rgb(cr, 0.3, 0.3, 0.3);
    for (int i = 0; i <= 5; ++i) {
        double val = maxVal * (1.0 - i / 5.0);
        std::string valStr = Utils::formatCurrency(val);
        cairo_text_extents(cr, valStr.c_str(), &extents);
        cairo_move_to(cr, chartX - extents.width - 5, chartY + i * chartHeight / 5.0 + extents.height / 2);
        cairo_show_text(cr, valStr.c_str());
    }
}

void ReportingModule::drawLineChart(CairoContext* cr_ptr, double x, double y, double width, double height,
                                     const std::vector<double>& values, const std::vector<std::string>& labels,
                                     const std::string& chartTitle) {
    if (values.size() < 2) return;
    cairo_t* cr = reinterpret_cast<cairo_t*>(cr_ptr);
    
    // Find max/min for scaling
    double maxVal = *std::max_element(values.begin(), values.end());
    double minVal = *std::min_element(values.begin(), values.end());
    double range = maxVal - minVal;
    if (range == 0.0) range = 1.0;
    
    // Draw title
    cairo_set_font_size(cr, 12);
    cairo_set_source_rgb(cr, 0.0, 0.0, 0.5);
    cairo_text_extents_t extents;
    cairo_text_extents(cr, chartTitle.c_str(), &extents);
    cairo_move_to(cr, x + (width - extents.width) / 2, y - 10);
    cairo_show_text(cr, chartTitle.c_str());
    
    // Chart area
    double chartX = x + 40;
    double chartY = y;
    double chartWidth = width - 80;
    double chartHeight = height - 40;
    
    // Draw grid lines
    cairo_set_source_rgb(cr, 0.9, 0.9, 0.9);
    cairo_set_line_width(cr, 0.5);
    for (int i = 0; i <= 5; ++i) {
        double gridY = chartY + i * chartHeight / 5.0;
        cairo_move_to(cr, chartX, gridY);
        cairo_line_to(cr, chartX + chartWidth, gridY);
        cairo_stroke(cr);
    }
    
    // Draw line
    cairo_set_source_rgb(cr, 0.2, 0.4, 0.8);
    cairo_set_line_width(cr, 2.0);
    for (size_t i = 0; i < values.size(); ++i) {
        double pointX = chartX + (i * chartWidth / (values.size() - 1));
        double pointY = chartY + chartHeight - ((values[i] - minVal) / range) * chartHeight;
        
        if (i == 0) {
            cairo_move_to(cr, pointX, pointY);
        } else {
            cairo_line_to(cr, pointX, pointY);
        }
    }
    cairo_stroke(cr);
    
    // Draw points
    cairo_set_source_rgb(cr, 0.2, 0.4, 0.8);
    for (size_t i = 0; i < values.size(); ++i) {
        double pointX = chartX + (i * chartWidth / (values.size() - 1));
        double pointY = chartY + chartHeight - ((values[i] - minVal) / range) * chartHeight;
        cairo_arc(cr, pointX, pointY, 3, 0, 2 * M_PI);
        cairo_fill(cr);
    }
}

void ReportingModule::addChartsToPDF(CairoContext* cr_ptr, sql::ResultSet* res, const std::string& title,
                                      const std::vector<std::string>& headers, double& yPos,
                                      double pageWidth, double pageHeight) {
    if (!res) return;
    // Note: cr_ptr is already CairoContext*, chart functions will cast internally
    
    // Collect data for charts
    std::vector<double> chartValues;
    std::vector<std::string> chartLabels;
    std::string valueColumn, labelColumn;
    
    // Determine chart type based on report title
    bool needsChart = false;
    bool isPieChart = false;
    bool isBarChart = false;
    bool isLineChart = false;
    std::string chartTitleText = "";
    
    if (title.find("Sales Summary") != std::string::npos) {
        // Pie chart: Top days by revenue
        needsChart = true;
        isPieChart = true;
        valueColumn = "total_revenue";
        labelColumn = "sale_date";
        chartTitleText = "Revenue Distribution by Date";
    } else if (title.find("Product Performance") != std::string::npos) {
        // Pie chart: Top products by revenue
        needsChart = true;
        isPieChart = true;
        valueColumn = "total_revenue";
        labelColumn = "product_name";
        chartTitleText = "Top Products by Revenue";
    } else if (title.find("Employee Performance") != std::string::npos) {
        // Pie chart: Sales distribution by employee
        needsChart = true;
        isPieChart = true;
        valueColumn = "total_revenue";
        labelColumn = "full_name";
        chartTitleText = "Sales Distribution by Employee";
    } else if (title.find("Monthly Sales") != std::string::npos) {
        // Bar chart: Daily revenue
        needsChart = true;
        isBarChart = true;
        valueColumn = "revenue";
        labelColumn = "day";
        chartTitleText = "Daily Revenue Breakdown";
    } else if (title.find("Daily Sales") != std::string::npos) {
        // Line chart: Sales trend throughout the day
        needsChart = true;
        isLineChart = true;
        valueColumn = "total_amount";
        labelColumn = "sale_time";
        chartTitleText = "Sales Trend Throughout the Day";
    } else if (title.find("Inventory") != std::string::npos) {
        // Pie chart: Inventory value by category
        needsChart = true;
        isPieChart = true;
        valueColumn = "inventory_value";
        labelColumn = "category_name";
        chartTitleText = "Inventory Value Distribution by Category";
    }
    
    if (!needsChart) return;
    
    // Collect data (limit to top 8 for pie charts)
    int maxItems = isPieChart ? 8 : 15;
    int count = 0;
    
    while (res->next() && count < maxItems) {
        try {
            double value = res->getDouble(valueColumn);
            std::string label = res->getString(labelColumn);
            
            // Skip 0% values - they clutter the pie chart and cause overlapping labels
            // The table above already shows all data including 0% values
            if (value <= 0.0) {
                continue;
            }
            
            // Truncate label for display
            if (label.length() > 20) {
                label = label.substr(0, 17) + "...";
            }
            
            chartValues.push_back(value);
            chartLabels.push_back(label);
            count++;
        } catch (...) {
            // Skip invalid rows
            continue;
        }
    }
    
    if (chartValues.empty()) return;
    
    // Check if we need a new page
    double chartHeight = 250.0;
    cairo_t* cr = reinterpret_cast<cairo_t*>(cr_ptr);
    if (yPos + chartHeight > pageHeight - 50) {
        cairo_show_page(cr);
        yPos = 50;
    }
    
    // Draw chart
    double chartWidth = pageWidth - 100.0;
    double chartX = 50.0;
    
    if (isPieChart) {
        double centerX = chartX + chartWidth / 2;
        // Move chart down more to make room for title and labels (title is now at radius + 90 above center)
        double centerY = yPos + chartHeight / 2 + 60; // More space for title and labels
        double radius = std::min(chartWidth, chartHeight) / 3.8; // Slightly smaller to fit title and labels
        drawPieChart(cr_ptr, centerX, centerY, radius, chartValues, chartLabels, chartTitleText);
    } else if (isBarChart) {
        drawBarChart(cr_ptr, chartX, yPos, chartWidth, chartHeight, chartValues, chartLabels, chartTitleText);
    } else if (isLineChart) {
        drawLineChart(cr_ptr, chartX, yPos, chartWidth, chartHeight, chartValues, chartLabels, chartTitleText);
    }
    
    yPos += chartHeight + 20;
}
#endif

void ReportingModule::displayReport(const std::string& title,
                                   sql::ResultSet* resultSet) {
    try {
        if (!resultSet) {
            UI::printWarning("No data to display.");
            return;
        }
        
        sql::ResultSetMetaData* metaData = resultSet->getMetaData();
        int columnCount = metaData->getColumnCount();
        
        // Print column headers
        std::cout << "\n";
        for (int i = 1; i <= columnCount; ++i) {
            std::cout << std::left << std::setw(20) << metaData->getColumnName(i);
        }
        std::cout << std::endl;
        std::cout << std::string(columnCount * 20, '-') << std::endl;
        
        // Print data with proper formatting
        std::cout << std::fixed << std::setprecision(2);
        
        while (resultSet->next()) {
            for (int i = 1; i <= columnCount; ++i) {
                int colType = metaData->getColumnType(i);
                
                // Check if column is numeric (DECIMAL, DOUBLE, FLOAT)
                if (colType == sql::DataType::DECIMAL || 
                    colType == sql::DataType::DOUBLE) {
                    // Format numbers to 2 decimal places
                    double value = resultSet->getDouble(i);
                    std::cout << std::left << std::setw(20) << value;
                } else if (colType == sql::DataType::INTEGER || 
                           colType == sql::DataType::BIGINT ||
                           colType == sql::DataType::TINYINT ||
                           colType == sql::DataType::SMALLINT) {
                    // Integer types - no decimal
                    std::cout << std::left << std::setw(20) << resultSet->getInt(i);
                } else {
                    // String types
                    std::cout << std::left << std::setw(20) << resultSet->getString(i);
                }
            }
            std::cout << std::endl;
        }
        
        std::cout << std::endl;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Error displaying report: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error displaying report" << std::endl;
    }
}

bool ReportingModule::hasReportPermission() const {
    try {
        if (!currentUser) {
            return false;
        }
        
        return currentUser->hasPermission("view_reports");
    } catch (...) {
        return false;
    }
}
void ReportingModule::printStatisticalSummary(const std::vector<double>& data, const std::string& label) {
    if (data.empty()) return;
    
    // Calculate statistics
    double sum = std::accumulate(data.begin(), data.end(), 0.0);
    double mean = sum / data.size();
    
    // Calculate median
    std::vector<double> sortedData = data;
    std::sort(sortedData.begin(), sortedData.end());
    double median = 0.0;
    if (sortedData.size() % 2 == 0) {
        median = (sortedData[sortedData.size() / 2 - 1] + sortedData[sortedData.size() / 2]) / 2.0;
    } else {
        median = sortedData[sortedData.size() / 2];
    }
    
    // Min and Max
    double minVal = *std::min_element(data.begin(), data.end());
    double maxVal = *std::max_element(data.begin(), data.end());
    
    // Standard Deviation
    double variance = 0.0;
    for (double val : data) {
        variance += (val - mean) * (val - mean);
    }
    variance /= data.size();
    double stdDev = std::sqrt(variance);
    
    // Growth Rate (first vs last)
    double growthRate = 0.0;
    if (data.size() >= 2 && data[0] != 0) {
        growthRate = ((data.back() - data.front()) / data.front()) * 100.0;
    }
    
    std::cout << "\n";
    UI::printSectionTitle("=== STATISTICAL SUMMARY: " + label + " ===");
    UI::printCentered("Mean: " + Utils::formatCurrency(mean));
    UI::printCentered("Median: " + Utils::formatCurrency(median));
    UI::printCentered("Minimum: " + Utils::formatCurrency(minVal));
    UI::printCentered("Maximum: " + Utils::formatCurrency(maxVal));
    UI::printCentered("Standard Deviation: " + Utils::formatCurrency(stdDev));
    if (data.size() >= 2) {
        std::string growthColor = growthRate >= 0 ? UI::COLOR_BRIGHT_GREEN : UI::COLOR_BRIGHT_RED;
        std::ostringstream growthStream;
        growthStream << std::fixed << std::setprecision(2) << growthRate;
        UI::printCentered("Growth Rate: " + growthColor + growthStream.str() + "%" + UI::COLOR_RESET);
        
        // Explanations for managers/admins (why growth is positive/negative)
        std::cout << "\n";
        if (growthRate > 5.0) {
            UI::printSectionTitle("=== 📈 STRONG POSITIVE GROWTH INSIGHT ===");
            UI::printCentered("Sales are increasing significantly over this period.", UI::COLOR_BRIGHT_GREEN);
            UI::printCentered("Possible reasons: successful campaigns, strong product demand, or seasonality.", UI::COLOR_BRIGHT_WHITE);
            UI::printCentered("Recommendation: Ensure stock is sufficient and maintain current strategy.", UI::COLOR_BRIGHT_CYAN);
        } else if (growthRate > 0.5) {
            UI::printSectionTitle("=== 📈 MODERATE GROWTH INSIGHT ===");
            UI::printCentered("Sales are growing steadily.", UI::COLOR_BRIGHT_GREEN);
            UI::printCentered("This may indicate healthy, sustainable performance.", UI::COLOR_BRIGHT_WHITE);
            UI::printCentered("Recommendation: Monitor trends and look for ways to accelerate growth.", UI::COLOR_BRIGHT_CYAN);
        } else if (growthRate < -5.0) {
            UI::printSectionTitle("=== ⚠️ STRONG NEGATIVE GROWTH INSIGHT ===");
            UI::printCentered("Sales are declining sharply over this period.", UI::COLOR_BRIGHT_RED);
            UI::printCentered("Possible reasons: low stock, weaker demand, competition, or end of season.", UI::COLOR_BRIGHT_WHITE);
            UI::printCentered("Recommendation: Check stock levels, review pricing, and consider promotions.", UI::COLOR_BRIGHT_CYAN);
        } else if (growthRate < -0.5) {
            UI::printSectionTitle("=== ⚠️ SLIGHT NEGATIVE GROWTH INSIGHT ===");
            UI::printCentered("Sales have decreased slightly.", UI::COLOR_BRIGHT_YELLOW);
            UI::printCentered("This may be an early warning sign of a slowing trend.", UI::COLOR_BRIGHT_WHITE);
            UI::printCentered("Recommendation: Monitor closely and investigate potential causes.", UI::COLOR_BRIGHT_CYAN);
        } else {
            UI::printSectionTitle("=== ⚖️ STABLE PERFORMANCE INSIGHT ===");
            UI::printCentered("Sales are relatively stable with minimal change.", UI::COLOR_BRIGHT_WHITE);
            UI::printCentered("This is normal if the business is in a mature, steady phase.", UI::COLOR_BRIGHT_WHITE);
            UI::printCentered("Recommendation: Look for opportunities to innovate or grow segments.", UI::COLOR_BRIGHT_CYAN);
        }
    }
    std::cout << "\n";
}

bool ReportingModule::generateSalesComparisonReport(int month, int year) {
    try {
        if (!hasReportPermission()) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (month < 1 || month > 12 || year < 2000 || year > 2100) {
            UI::printError("Invalid month or year");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Advanced SQL: Subqueries, CASE statements, UNION
        // Compare current month with previous month
        int prevMonth = month - 1;
        int prevYear = year;
        if (prevMonth < 1) {
            prevMonth = 12;
            prevYear = year - 1;
        }
        
        std::string query = 
            "SELECT "
            "  'Current Month' as period, "
            "  COUNT(*) as total_sales, "
            "  SUM(total_amount) as total_revenue, "
            "  AVG(total_amount) as avg_sale, "
            "  SUM(discount_amount) as total_discounts, "
            "  SUM(tax_amount) as total_tax "
            "FROM sales "
            "WHERE MONTH(created_at) = ? AND YEAR(created_at) = ? "
            "  AND sale_status = 'COMPLETED' "
            "UNION ALL "
            "SELECT "
            "  'Previous Month' as period, "
            "  COUNT(*) as total_sales, "
            "  SUM(total_amount) as total_revenue, "
            "  AVG(total_amount) as avg_sale, "
            "  SUM(discount_amount) as total_discounts, "
            "  SUM(tax_amount) as total_tax "
            "FROM sales "
            "WHERE MONTH(created_at) = ? AND YEAR(created_at) = ? "
            "  AND sale_status = 'COMPLETED'";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setInt(1, month);
        pstmt->setInt(2, year);
        pstmt->setInt(3, prevMonth);
        pstmt->setInt(4, prevYear);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        std::vector<std::string> headers = {"Period", "Sales Count", "Total Revenue", "Avg Sale", "Discounts", "Tax"};
        std::vector<int> widths = {15, 12, 15, 12, 12, 12};
        
        UI::printHeaderForTable("SALES COMPARISON REPORT", widths);
        UI::printCentered("Current: " + std::to_string(month) + "/" + std::to_string(year) + 
                         " vs Previous: " + std::to_string(prevMonth) + "/" + std::to_string(prevYear));
        std::cout << std::endl;
        Utils::printTableHeader(headers, widths);
        
        double currentRevenue = 0.0, prevRevenue = 0.0;
        int currentSales = 0, prevSales = 0;
        
        while (res && res->next()) {
            std::string period = res->getString("period");
            double revenue = res->getDouble("total_revenue");
            int sales = res->getInt("total_sales");
            
            if (period == "Current Month") {
                currentRevenue = revenue;
                currentSales = sales;
            } else {
                prevRevenue = revenue;
                prevSales = sales;
            }
            
            std::vector<std::string> row = {
                period,
                std::to_string(sales),
                Utils::formatCurrency(revenue),
                Utils::formatCurrency(res->getDouble("avg_sale")),
                Utils::formatCurrency(res->getDouble("total_discounts")),
                Utils::formatCurrency(res->getDouble("total_tax"))
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        
        // Calculate percentage change using CASE statement in SQL
        std::string comparisonQuery = 
            "SELECT "
            "  CASE "
            "    WHEN prev.total_revenue = 0 THEN 0 "
            "    ELSE ((curr.total_revenue - prev.total_revenue) / prev.total_revenue * 100) "
            "  END as revenue_change_pct, "
            "  CASE "
            "    WHEN prev.total_sales = 0 THEN 0 "
            "    ELSE ((curr.total_sales - prev.total_sales) / prev.total_sales * 100) "
            "  END as sales_change_pct "
            "FROM ("
            "  SELECT COUNT(*) as total_sales, SUM(total_amount) as total_revenue "
            "  FROM sales "
            "  WHERE MONTH(created_at) = ? AND YEAR(created_at) = ? "
            "    AND sale_status = 'COMPLETED'"
            ") curr, "
            "("
            "  SELECT COUNT(*) as total_sales, SUM(total_amount) as total_revenue "
            "  FROM sales "
            "  WHERE MONTH(created_at) = ? AND YEAR(created_at) = ? "
            "    AND sale_status = 'COMPLETED'"
            ") prev";
        
        auto pstmt2 = db->prepareStatement(comparisonQuery);
        if (pstmt2) {
            pstmt2->setInt(1, month);
            pstmt2->setInt(2, year);
            pstmt2->setInt(3, prevMonth);
            pstmt2->setInt(4, prevYear);
            
            std::unique_ptr<sql::ResultSet> res2(pstmt2->executeQuery());
            
            if (res2 && res2->next()) {
                double revenueChange = res2->getDouble("revenue_change_pct");
                double salesChange = res2->getDouble("sales_change_pct");
                
                std::cout << "\n";
                UI::printSectionTitle("=== COMPARISON ANALYSIS ===");
                
                std::string revenueColor = revenueChange >= 0 ? UI::COLOR_BRIGHT_GREEN : UI::COLOR_BRIGHT_RED;
                std::string salesColor = salesChange >= 0 ? UI::COLOR_BRIGHT_GREEN : UI::COLOR_BRIGHT_RED;
                
                std::ostringstream revStream, salesStream;
                revStream << std::fixed << std::setprecision(2) << revenueChange;
                salesStream << std::fixed << std::setprecision(2) << salesChange;
                UI::printCentered("Revenue Change: " + revenueColor + revStream.str() + "%" + UI::COLOR_RESET);
                UI::printCentered("Sales Count Change: " + salesColor + salesStream.str() + "%" + UI::COLOR_RESET);
                
                if (prevRevenue > 0) {
                    double absoluteChange = currentRevenue - prevRevenue;
                    std::string changeSign = (absoluteChange >= 0 ? "+" : "");
                    UI::printCentered("Absolute Revenue Change: " + changeSign + Utils::formatCurrency(absoluteChange));
                }
            }
        }
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error generating sales comparison report" << std::endl;
        return false;
    }
}

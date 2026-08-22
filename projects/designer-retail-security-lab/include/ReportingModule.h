#ifndef REPORTING_MODULE_H
#define REPORTING_MODULE_H

#include "User.h"
#include "Database.h"
#include <string>
#include <vector>
#include <memory>

// Forward declarations (Cairo types will be defined when Cairo is included)
// Note: sql namespace is already defined by MySQL Connector headers included via Database.h
// Use opaque pointer type to avoid cairo_t redefinition conflicts
typedef void* CairoContext;

// Types of reports we can generate
enum class ReportType {
    SALES_SUMMARY,
    INVENTORY_STATUS,
    LOW_STOCK,
    EMPLOYEE_PERFORMANCE,
    DAILY_SALES,
    MONTHLY_SALES,
    PRODUCT_PERFORMANCE
};

// Filter options for reports
struct ReportFilter {
    std::string startDate;
    std::string endDate;
    int productId;
    int categoryId;
    int userId;
    
    ReportFilter() : productId(-1), categoryId(-1), userId(-1) {}
};

// Generates reports and exports them
class ReportingModule {
private:
    Database* db;
    User* currentUser;
    
    // Check if date is in YYYY-MM-DD format
    bool validateDateFormat(const std::string& date);
    
    // Make sure start date is before end date
    bool validateDateRange(const std::string& startDate, const std::string& endDate);
    
public:
    ReportingModule(User* user);
    ~ReportingModule();
    
    // Generate sales summary for date range
    bool generateSalesSummary(const std::string& startDate, const std::string& endDate);
    
    // Generate inventory report
    bool generateInventoryReport();
    
    // Generate low stock alert report
    bool generateLowStockReport();
    
    // Generate employee performance report
    bool generateEmployeePerformanceReport(const std::string& startDate, 
                                          const std::string& endDate);
    
    // Generate daily sales report
    bool generateDailySalesReport(const std::string& date);
    
    // Generate monthly sales report
    bool generateMonthlySalesReport(int month, int year);
    
    // Generate product performance report
    bool generateProductPerformanceReport(const std::string& startDate,
                                         const std::string& endDate);
    
    // Export to CSV file
    bool exportToCSV(const std::string& query, const std::string& filename);
    
    // Export to CSV with custom formatting
    bool exportToCSV(const std::string& query, const std::vector<std::string>& headers, 
                     const std::string& filename, bool formatCurrency = false);
    
    // Export to text file
    bool exportToText(const std::string& content, const std::string& filename);
    
    // Export to PDF file using Cairo
    bool exportToPDF(const std::string& query, const std::vector<std::string>& headers,
                     const std::string& filename, const std::string& title = "Report",
                     bool formatCurrency = false, const std::string& dateRange = "");
    
    // Helper functions for chart generation (always declared, implementation is conditional)
    void drawPieChart(CairoContext* cr, double centerX, double centerY, double radius,
                      const std::vector<double>& values, const std::vector<std::string>& labels,
                      const std::string& chartTitle = "");
    void drawBarChart(CairoContext* cr, double x, double y, double width, double height,
                      const std::vector<double>& values, const std::vector<std::string>& labels,
                      const std::string& chartTitle);
    void drawLineChart(CairoContext* cr, double x, double y, double width, double height,
                       const std::vector<double>& values, const std::vector<std::string>& labels,
                       const std::string& chartTitle);
    void addChartsToPDF(CairoContext* cr, sql::ResultSet* res, const std::string& title,
                        const std::vector<std::string>& headers, double& yPos,
                        double pageWidth, double pageHeight);
    
    // Compare sales month-over-month (uses some fancy SQL)
    bool generateSalesComparisonReport(int month, int year);
    
    // Calculate and show stats (mean, median, std dev, etc)
    void printStatisticalSummary(const std::vector<double>& revenues, const std::string& label);
    
    // Show report on screen
    void displayReport(const std::string& title, 
                      sql::ResultSet* resultSet);
    
    // Check if user can view reports
    bool hasReportPermission() const;
    
    // Get current user
    User* getCurrentUser() const { return currentUser; }
};

#endif // REPORTING_MODULE_H

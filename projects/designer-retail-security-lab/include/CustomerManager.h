#ifndef CUSTOMER_MANAGER_H
#define CUSTOMER_MANAGER_H

#include "Database.h"
#include "User.h"
#include <string>
#include <vector>
#include <memory>

// Customer management - CRUD, auto-segmentation, loyalty points

enum class CustomerSegment {
    NEW,
    REGULAR,
    PREMIUM,
    VIP,
    AT_RISK
};

struct Customer {
    int customerId;
    std::string name;
    std::string email;
    std::string phone;
    CustomerSegment segment;
    double totalPurchases;
    int loyaltyPoints;
    std::string lastPurchaseDate;
    std::string remarks;
    std::string createdAt;
    
    Customer() : customerId(0), segment(CustomerSegment::NEW), totalPurchases(0.0), loyaltyPoints(0) {}
    
    // Getters
    int getCustomerId() const { return customerId; }
    std::string getName() const { return name; }
    std::string getEmail() const { return email; }
    std::string getPhone() const { return phone; }
    CustomerSegment getSegment() const { return segment; }
    double getTotalPurchases() const { return totalPurchases; }
    int getLoyaltyPoints() const { return loyaltyPoints; }
    
    std::string getSegmentString() const {
        switch(segment) {
            case CustomerSegment::VIP: return "VIP";
            case CustomerSegment::PREMIUM: return "Premium";
            case CustomerSegment::REGULAR: return "Regular";
            case CustomerSegment::NEW: return "New";
            case CustomerSegment::AT_RISK: return "At-Risk";
            default: return "Unknown";
        }
    }
    
    static CustomerSegment stringToSegment(const std::string& str) {
        if (str == "VIP") return CustomerSegment::VIP;
        if (str == "Premium") return CustomerSegment::PREMIUM;
        if (str == "Regular") return CustomerSegment::REGULAR;
        if (str == "At-Risk") return CustomerSegment::AT_RISK;
        return CustomerSegment::NEW;
    }
    
    void display() const;
};

class CustomerManager {
private:
    Database* db;
    User* currentUser;
    
    // Customer segmentation thresholds
    const double VIP_THRESHOLD = 20000.0;
    const double PREMIUM_THRESHOLD = 5000.0;
    const double REGULAR_THRESHOLD = 500.0;
    const int AT_RISK_DAYS = 90;
    
    // Determine customer segment based on purchase history
    CustomerSegment determineSegment(double totalPurchases, int daysSinceLastPurchase);
    
    // Generate automatic remark based on customer segment
    std::string generateAutoRemark(const Customer& customer);
    
    // Log customer management activity
    void logActivity(const std::string& activityType, const std::string& description);
    
public:
    CustomerManager(User* user);
    ~CustomerManager();
    
    // Create new customer record
    bool createCustomer(const std::string& name, const std::string& email,
                       const std::string& phone, const std::string& remarks = "");
    
    // Update customer information
    bool updateCustomer(int customerId, const std::string& name,
                       const std::string& email, const std::string& phone,
                       const std::string& remarks);
    
    // Manually override customer segment (admin only)
    bool setCustomerSegment(int customerId, CustomerSegment segment,
                           const std::string& reason);
    
    // Add remark or note to customer record
    bool addCustomerRemark(int customerId, const std::string& remark);
    
    // Retrieve customer by ID
    std::unique_ptr<Customer> getCustomer(int customerId);
    
    // Search customers by name, email, or phone
    std::vector<Customer> searchCustomers(const std::string& searchTerm);
    
    // Get all customers in specified segment
    std::vector<Customer> getCustomersBySegment(CustomerSegment segment);
    
    // Get all active customers
    std::vector<Customer> getAllCustomers();
    
    // Automatically update all customer segments based on purchase data
    int autoUpdateAllSegments();
    
    // Automatically update single customer segment
    bool autoUpdateCustomerSegment(int customerId);
    
    // Get customers requiring attention (at-risk or new without repeat purchase)
    std::vector<Customer> getCustomersNeedingAttention();
    
    // Display segment distribution statistics
    void displaySegmentStatistics();
    
    // Display customer list in formatted table
    void displayCustomers(const std::vector<Customer>& customers);
    
    // View customer purchase history
    void viewCustomerPurchaseHistory(int customerId);
    
    // Display loyalty points transaction history
    void displayLoyaltyPointsHistory(int customerId);
    
    // Delete customer (only if no purchase history exists)
    bool deleteCustomer(int customerId);
};

#endif // CUSTOMER_MANAGER_H

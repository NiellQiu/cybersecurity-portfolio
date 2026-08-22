#ifndef COUPON_MANAGER_H
#define COUPON_MANAGER_H

#include "User.h"
#include "Database.h"
#include <string>
#include <vector>

// Handles coupons - create, view, manage
class CouponManager {
private:
    Database* db;
    User* currentUser;
    
public:
    CouponManager(User* user);
    ~CouponManager();
    
    // Create new coupon
    bool createCoupon(const std::string& couponCode,
                     const std::string& description,
                     const std::string& discountType,
                     double discountValue,
                     double minPurchase,
                     double maxDiscount,
                     const std::string& validFrom,
                     const std::string& validUntil,
                     int usageLimit);
    
    // Show all coupons
    void viewCoupons();
    
    // Show only active coupons
    void viewActiveCoupons();
    
    // Check if coupon code is already taken
    bool couponCodeExists(const std::string& couponCode);
};

#endif // COUPON_MANAGER_H







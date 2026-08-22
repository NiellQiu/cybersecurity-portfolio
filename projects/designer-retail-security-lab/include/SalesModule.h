#ifndef SALES_MODULE_H
#define SALES_MODULE_H

#include "Product.h"
#include "User.h"
#include "Database.h"
#include <vector>
#include <memory>
#include <string>

// Types of discounts we support
enum class DiscountType {
    NONE,
    PERCENTAGE,
    FIXED,
    COUPON
};

// Payment methods
enum class PaymentMethod {
    CASH,
    CARD,
    MOBILE,
    BANK_TRANSFER
};

// Item in shopping cart
struct CartItem {
    std::unique_ptr<Product> product;
    int quantity;
    double subtotal;
    double taxAmount;
    double total;
    
    CartItem(std::unique_ptr<Product> prod, int qty);
    void calculateTotals();
};

// Sale/transaction data
class Sale {
private:
    int saleId;
    std::string saleNumber;
    std::time_t saleDate;
    int userId;
    int customerId;
    double subtotal;
    double discountAmount;
    DiscountType discountType;
    std::string discountValue;
    double taxAmount;
    double totalAmount;
    PaymentMethod paymentMethod;
    double paymentAmount;
    double changeAmount;
    int loyaltyPoints;
    
public:
    Sale();
    
    void setSaleId(int id) { saleId = id; }
    void setSaleNumber(const std::string& num) { saleNumber = num; }
    void setSaleDate(std::time_t date) { saleDate = date; }
    void setUserId(int id) { userId = id; }
    void setCustomerId(int id) { customerId = id; }
    void setSubtotal(double amt) { subtotal = amt; }
    void setDiscountAmount(double amt) { discountAmount = amt; }
    void setDiscountType(DiscountType type) { discountType = type; }
    void setDiscountValue(const std::string& val) { discountValue = val; }
    void setTaxAmount(double amt) { taxAmount = amt; }
    void setTotalAmount(double amt) { totalAmount = amt; }
    void setPaymentMethod(PaymentMethod method) { paymentMethod = method; }
    void setPaymentAmount(double amt) { paymentAmount = amt; }
    void setChangeAmount(double amt) { changeAmount = amt; }
    void setLoyaltyPoints(int points) { loyaltyPoints = points; }
    
    int getSaleId() const { return saleId; }
    std::string getSaleNumber() const { return saleNumber; }
    std::time_t getSaleDate() const { return saleDate; }
    int getUserId() const { return userId; }
    int getCustomerId() const { return customerId; }
    double getSubtotal() const { return subtotal; }
    double getDiscountAmount() const { return discountAmount; }
    DiscountType getDiscountType() const { return discountType; }
    std::string getDiscountValue() const { return discountValue; }
    double getTaxAmount() const { return taxAmount; }
    double getTotalAmount() const { return totalAmount; }
    PaymentMethod getPaymentMethod() const { return paymentMethod; }
    double getPaymentAmount() const { return paymentAmount; }
    double getChangeAmount() const { return changeAmount; }
    int getLoyaltyPoints() const { return loyaltyPoints; }
};

// Sales processing, cart management, checkout, and receipt generation
class SalesModule {
private:
    Database* db;
    User* currentUser;
    std::vector<std::unique_ptr<CartItem>> cart;
    Sale currentSale;
    
    // Recalculate cart totals (subtotal, tax, discount, total)
    void calculateCartTotals();
    
    // Internal discount application logic
    void applyDiscount(DiscountType type, double value, const std::string& code = "");
    
    // Validate coupon code and retrieve discount details
    bool validateCoupon(const std::string& couponCode, double& discountValue, 
                       DiscountType& type);
    
public:
    SalesModule(User* user);
    ~SalesModule();
    
    // Allow access to current sale for payment display
    const Sale& getCurrentSale() const;
    
    // Add product to cart using barcode
    bool addToCart(const std::string& barcode, int quantity = 1);
    
    // Add product to cart using product ID
    bool addToCartById(int productId, int quantity = 1);
    
    // Remove item from cart by index
    bool removeFromCart(int index);
    
    // Update quantity for cart item
    bool updateCartItemQuantity(int index, int newQuantity);
    
    // Clear all items from cart
    void clearCart();
    
    // Get read-only access to cart items
    const std::vector<std::unique_ptr<CartItem>>& getCartItems() const { return cart; }
    
    // Display cart contents in formatted table
    void displayCart();
    
    // Apply percentage discount (0-100%)
    bool applyPercentageDiscount(double percentage);
    
    // Apply fixed dollar amount discount
    bool applyFixedDiscount(double amount);
    
    // Apply coupon code discount
    bool applyCoupon(const std::string& couponCode);
    
    // Display all available active coupons
    void displayAvailableCoupons();
    
    // Process checkout transaction (customerId = 0 for walk-in)
    bool checkout(int customerId, PaymentMethod method, double paymentAmount);
    
    // Print receipt to console and save to file
    void printReceipt(int saleId);
    
    // Get cart subtotal before tax and discounts
    double getSubtotal() const;
    
    // Get calculated tax amount
    double getTaxAmount() const;
    
    // Get final total after discounts and tax
    double getTotal() const;
    
    // Get total discount amount applied
    double getDiscountAmount() const;
    
    // Generate unique sale number with timestamp
    std::string generateSaleNumber();
};

#endif // SALES_MODULE_H

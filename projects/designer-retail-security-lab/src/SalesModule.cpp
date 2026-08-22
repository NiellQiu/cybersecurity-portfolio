#include "SalesModule.h"
#include "InventoryManager.h"
#include "Utils.h"
#include "Config.h"
#include "Constants.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <fstream>
#include <sys/stat.h>
#ifdef _WIN32
    #include <direct.h>
#endif

// CartItem implementation
CartItem::CartItem(std::unique_ptr<Product> prod, int qty)
    : product(std::move(prod)), quantity(qty), subtotal(0.0), taxAmount(0.0), total(0.0) {
    if (product && quantity > 0) {
        calculateTotals();
    }
}

void CartItem::calculateTotals() {
    try {
        if (!product || quantity <= 0) {
            subtotal = taxAmount = total = 0.0;
            return;
        }
        
        subtotal = product->getPrice() * quantity;
        taxAmount = (subtotal * product->getTaxRate()) / BusinessConstants::PERCENTAGE_DIVISOR;
        total = subtotal + taxAmount;
        
    } catch (...) {
        std::cerr << "Error calculating cart item totals" << std::endl;
        subtotal = taxAmount = total = 0.0;
    }
}

// Sale implementation
Sale::Sale() 
    : saleId(0), saleNumber(""), saleDate(0), userId(0), customerId(0),
      subtotal(0.0), discountAmount(0.0), discountType(DiscountType::NONE), 
      taxAmount(0.0), totalAmount(0.0), paymentMethod(PaymentMethod::CASH), 
      paymentAmount(0.0), changeAmount(0.0), loyaltyPoints(0) {
}

// SalesModule implementation
SalesModule::SalesModule(User* user) : db(nullptr), currentUser(user) {
    try {
        db = Database::getInstance();
        if (!db) {
            UI::printError("Failed to get database instance");
        }
    } catch (const std::exception& e) {
        std::cerr << "Error initializing SalesModule: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error initializing SalesModule" << std::endl;
    }
}

SalesModule::~SalesModule() {
    clearCart();
}

bool SalesModule::addToCart(const std::string& barcode, int quantity) {
    try {
        if (!currentUser) {
            UI::printError("No user logged in");
            return false;
        }
        
        if (!Utils::isValidBarcode(barcode)) {
            UI::printError("Invalid barcode format");
            return false;
        }
        
        if (quantity <= 0 || quantity > BusinessConstants::MAX_QUANTITY_PER_ITEM) {
            UI::printError("Invalid quantity (must be 1-" + std::to_string(BusinessConstants::MAX_QUANTITY_PER_ITEM) + ")");
            return false;
        }
        
        // Get product from database
        InventoryManager invManager(currentUser);
        auto product = invManager.getProductByBarcode(barcode);
        
        if (!product) {
            UI::printError("Product not found with barcode: " + barcode);
            return false;
        }
        
        // Check stock availability
        if (product->getStockQuantity() < quantity) {
            UI::printError("Insufficient stock. Available: " + 
                      std::to_string(product->getStockQuantity()));
            return false;
        }
        
        // Check if product already in cart
        bool found = false;
        for (auto& item : cart) {
            if (item && item->product && 
                item->product->getProductId() == product->getProductId()) {
                int newQty = item->quantity + quantity;
                if (newQty > product->getStockQuantity()) {
                    UI::printError("Total quantity exceeds available stock");
                    return false;
                }
                item->quantity = newQty;
                item->calculateTotals();
                found = true;
                break;
            }
        }
        
        if (!found) {
            auto cartItem = std::make_unique<CartItem>(std::move(product), quantity);
            cart.push_back(std::move(cartItem));
        }
        
        calculateCartTotals();
        std::cout << "Product added to cart successfully!" << std::endl;
        return true;
        
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        return false;
    } catch (const std::exception& e) {
        std::cerr << "Error adding to cart: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Unknown error adding to cart" << std::endl;
        return false;
    }
}

bool SalesModule::addToCartById(int productId, int quantity) {
    try {
        if (productId <= 0) {
            UI::printError("Invalid product ID");
            return false;
        }
        
        InventoryManager invManager(currentUser);
        auto product = invManager.getProductById(productId);
        
        if (!product) {
            UI::printError("Product not found");
            return false;
        }
        
        return addToCart(product->getBarcode(), quantity);
        
    } catch (...) {
        std::cerr << "Error adding to cart by ID" << std::endl;
        return false;
    }
}

bool SalesModule::removeFromCart(int index) {
    try {
        if (index < 0 || index >= static_cast<int>(cart.size())) {
            UI::printError("Invalid cart index");
            return false;
        }
        
        cart.erase(cart.begin() + index);
        calculateCartTotals();
        
        std::cout << "Item removed from cart" << std::endl;
        return true;
        
    } catch (const std::exception& e) {
        std::cerr << "Error removing from cart: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error removing from cart" << std::endl;
        return false;
    }
}

bool SalesModule::updateCartItemQuantity(int index, int newQuantity) {
    try {
        if (index < 0 || index >= static_cast<int>(cart.size())) {
            UI::printError("Invalid cart index");
            return false;
        }
        
        if (newQuantity <= 0) {
            return removeFromCart(index);
        }
        
        if (newQuantity > 10000) {
            UI::printError("Quantity too large");
            return false;
        }
        
        auto& item = cart[index];
        if (!item || !item->product) {
            UI::printError("Invalid cart item");
            return false;
        }
        
        // Re-fetch product from database to get current stock (prevents stale data)
        InventoryManager invManager(currentUser);
        auto currentProduct = invManager.getProductById(item->product->getProductId());
        if (!currentProduct) {
            UI::printError("Product no longer exists");
            return false;
        }
        
        if (!currentProduct->getIsActive()) {
            UI::printError("Product is no longer active");
            return false;
        }
        
        if (newQuantity > currentProduct->getStockQuantity()) {
            UI::printError("Insufficient stock. Available: " + 
                      std::to_string(currentProduct->getStockQuantity()));
            return false;
        }
        
            // Refresh cart item with latest product data
        item->product = std::move(currentProduct);
        
        item->quantity = newQuantity;
        item->calculateTotals();
        calculateCartTotals();
        
        std::cout << "Quantity updated successfully" << std::endl;
        return true;
        
    } catch (...) {
        std::cerr << "Error updating cart item quantity" << std::endl;
        return false;
    }
}

void SalesModule::clearCart() {
    try {
        cart.clear();
        currentSale = Sale();
    } catch (...) {
        std::cerr << "Error clearing cart" << std::endl;
    }
}

void SalesModule::displayCart() {
    try {
        if (cart.empty()) {
            std::cout << "\n";
            UI::printCentered("Cart is empty.");
            return;
        }
        
        std::vector<std::string> headers = {"#", "Product", "Price", "Qty", "Subtotal", "Tax", "Total"};
        std::vector<int> widths = {3, 30, 10, 5, 12, 10, 12};
        
        UI::printHeaderForTable("SHOPPING CART", widths);
        Utils::printTableHeader(headers, widths);
        
        for (int i = 0; i < static_cast<int>(cart.size()); ++i) {
            const auto& item = cart[i];
            if (!item || !item->product) continue;
            
            std::vector<std::string> row = {
                std::to_string(i + 1),
                item->product->getProductName(),
                Utils::formatCurrency(item->product->getPrice()),
                std::to_string(item->quantity),
                Utils::formatCurrency(item->subtotal),
                Utils::formatCurrency(item->taxAmount),
                Utils::formatCurrency(item->total)
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        
        std::cout << "\n";
        std::string subtotalText = "Subtotal: " + Utils::formatCurrency(currentSale.getSubtotal());
        UI::printCentered(subtotalText, UI::COLOR_BRIGHT_YELLOW);
        
        if (currentSale.getDiscountAmount() > 0) {
            std::string discountText = "Discount: -" + Utils::formatCurrency(currentSale.getDiscountAmount());
            UI::printCentered(discountText, UI::COLOR_BRIGHT_GREEN);
        }
        
        std::string taxText = "Tax: " + Utils::formatCurrency(currentSale.getTaxAmount());
        UI::printCentered(taxText, UI::COLOR_BRIGHT_YELLOW);
        
        std::cout << "\n";
        std::string totalBox = "╔═══════════════════════════════════╗";
        UI::printCentered(totalBox, UI::COLOR_BRIGHT_GREEN + UI::COLOR_BOLD);
        std::string totalText = "║  TOTAL TO PAY: " + Utils::formatCurrency(currentSale.getTotalAmount()) + "  ║";
        UI::printCentered(totalText, UI::COLOR_BRIGHT_GREEN + UI::COLOR_BOLD);
        std::string totalBoxBottom = "╚═══════════════════════════════════╝";
        UI::printCentered(totalBoxBottom, UI::COLOR_BRIGHT_GREEN + UI::COLOR_BOLD);
        
        std::cout << "\n";
        UI::printCentered("Enter this amount to proceed with checkout", UI::COLOR_BRIGHT_CYAN);
        UI::printLine('=', 40);
        
    } catch (...) {
        std::cerr << "Error displaying cart" << std::endl;
    }
}

void SalesModule::calculateCartTotals() {
    try {
        double subtotal = 0.0;
        double taxAmount = 0.0;
        
        for (const auto& item : cart) {
            if (item) {
                subtotal += item->subtotal;
                taxAmount += item->taxAmount;
            }
        }
        
        currentSale.setSubtotal(subtotal);
        currentSale.setTaxAmount(taxAmount);
        
        // Apply discount if set
        double total = subtotal + taxAmount - currentSale.getDiscountAmount();
        if (total < 0) total = 0;
        
        currentSale.setTotalAmount(total);
        
    } catch (...) {
        std::cerr << "Error calculating cart totals" << std::endl;
    }
}

bool SalesModule::applyPercentageDiscount(double percentage) {
    try {
        if (percentage < 0.0 || percentage > 100.0) {
            UI::printError("Percentage must be between 0 and 100");
            return false;
        }
        
        if (cart.empty()) {
            UI::printError("Cart is empty");
            return false;
        }
        
        double discountAmount = (currentSale.getSubtotal() * percentage) / 100.0;
        currentSale.setDiscountAmount(discountAmount);
        currentSale.setDiscountType(DiscountType::PERCENTAGE);
        currentSale.setDiscountValue(std::to_string(percentage) + "%");
        
        calculateCartTotals();
        
        std::cout << "Percentage discount applied: " << percentage << "% (-"
                  << Utils::formatCurrency(discountAmount) << ")" << std::endl;
        
        return true;
        
    } catch (...) {
        std::cerr << "Error applying percentage discount" << std::endl;
        return false;
    }
}

bool SalesModule::applyFixedDiscount(double amount) {
    try {
        if (amount < 0.0 || amount > currentSale.getSubtotal()) {
            UI::printError("Invalid discount amount");
            return false;
        }
        
        if (cart.empty()) {
            UI::printError("Cart is empty");
            return false;
        }
        
        currentSale.setDiscountAmount(amount);
        currentSale.setDiscountType(DiscountType::FIXED);
        currentSale.setDiscountValue(Utils::formatCurrency(amount));
        
        calculateCartTotals();
        
        std::cout << "Fixed discount applied: -" << Utils::formatCurrency(amount) << std::endl;
        
        return true;
        
    } catch (...) {
        std::cerr << "Error applying fixed discount" << std::endl;
        return false;
    }
}

bool SalesModule::applyCoupon(const std::string& couponCode) {
    try {
        if (couponCode.empty()) {
            UI::printError("Coupon code cannot be empty");
            return false;
        }
        
        if (cart.empty()) {
            UI::printError("Cart is empty");
            return false;
        }
        
        double discountValue = 0.0;
        DiscountType type = DiscountType::NONE;
        
        if (validateCoupon(couponCode, discountValue, type)) {
            double discountAmount = 0.0;
            
            if (type == DiscountType::PERCENTAGE) {
                discountAmount = (currentSale.getSubtotal() * discountValue) / 100.0;
            } else if (type == DiscountType::FIXED) {
                discountAmount = discountValue;
            }
            
            currentSale.setDiscountAmount(discountAmount);
            currentSale.setDiscountType(DiscountType::COUPON);
            currentSale.setDiscountValue(couponCode);
            
            calculateCartTotals();
            
            std::cout << "Coupon applied successfully: " << couponCode 
                      << " (-" << Utils::formatCurrency(discountAmount) << ")" << std::endl;
            
            return true;
        }
        
        return false;
        
    } catch (...) {
        std::cerr << "Error applying coupon" << std::endl;
        return false;
    }
}

bool SalesModule::validateCoupon(const std::string& couponCode, double& discountValue,
                                DiscountType& type) {
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        std::string query = "SELECT discount_type, discount_value, min_purchase, "
                          "max_discount, usage_limit, times_used, valid_from, valid_until "
                          "FROM coupons WHERE coupon_code = ? AND is_active = TRUE";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setString(1, couponCode);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res || !res->next()) {
            UI::printError("Invalid or inactive coupon code");
            return false;
        }
        
        // Check validity dates
        std::string validFrom = res->getString("valid_from");
        std::string validUntil = res->getString("valid_until");
        std::string currentDate = Utils::getCurrentDate();
        
        if (currentDate < validFrom || currentDate > validUntil) {
            UI::printError("Coupon is not valid for current date");
            return false;
        }
        
        // Check minimum purchase amount
        double minPurchase = res->getDouble("min_purchase");
        if (currentSale.getSubtotal() < minPurchase) {
            UI::printError("Minimum purchase amount not met. Required: " +
                      Utils::formatCurrency(minPurchase));
            return false;
        }
        
        // Check usage limit
        int usageLimit = res->getInt("usage_limit");
        int timesUsed = res->getInt("times_used");
        
        if (usageLimit > 0 && timesUsed >= usageLimit) {
            UI::printError("Coupon usage limit exceeded");
            return false;
        }
        
        // Get discount details
        std::string discType = res->getString("discount_type");
        discountValue = res->getDouble("discount_value");
        
        if (discType == "PERCENTAGE") {
            type = DiscountType::PERCENTAGE;
            double maxDiscount = res->getDouble("max_discount");
            if (maxDiscount > 0) {
                double calculated = (currentSale.getSubtotal() * discountValue) / 100.0;
                if (calculated > maxDiscount) {
                    discountValue = (maxDiscount / currentSale.getSubtotal()) * 100.0;
                }
            }
        } else if (discType == "FIXED") {
            type = DiscountType::FIXED;
        } else {
            UI::printError("Unknown discount type");
            return false;
        }
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error validating coupon: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error validating coupon" << std::endl;
        return false;
    }
}

void SalesModule::displayAvailableCoupons() {
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return;
        }
        
        std::string currentDate = Utils::getCurrentDate();
        
        std::string query = "SELECT coupon_code, description, discount_type, discount_value, "
                          "min_purchase, max_discount, valid_from, valid_until, "
                          "usage_limit, times_used, is_active "
                          "FROM coupons "
                          "WHERE is_active = 1 AND valid_from <= ? AND valid_until >= ? "
                          "ORDER BY discount_value DESC";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            std::cerr << "Error preparing statement" << std::endl;
            return;
        }
        
        pstmt->setString(1, currentDate);
        pstmt->setString(2, currentDate);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res) {
            std::cerr << "Error fetching coupons" << std::endl;
            return;
        }
        
        std::vector<std::string> headers = {"Code", "Description", "Discount", "Min Purchase", "Valid Until"};
        std::vector<int> widths = {15, 30, 12, 15, 12};
        
        UI::printHeaderForTable("AVAILABLE COUPONS/VOUCHERS", widths);
        Utils::printTableHeader(headers, widths);
        
        int count = 0;
        while (res->next()) {
            std::string couponCode = res->getString("coupon_code");
            std::string description = res->getString("description");
            std::string discountType = res->getString("discount_type");
            double discountValue = res->getDouble("discount_value");
            double minPurchase = res->getDouble("min_purchase");
            double maxDiscount = res->getDouble("max_discount");
            std::string validUntil = res->getString("valid_until");
            int usageLimit = res->getInt("usage_limit");
            int timesUsed = res->getInt("times_used");
            
            // See if coupon hit its usage limit
            if (usageLimit > 0 && timesUsed >= usageLimit) {
                continue;  // Skip this coupon
            }
            
            count++;
            
            std::string discountStr;
            if (discountType == "PERCENTAGE") {
                discountStr = std::to_string((int)discountValue) + "%";
                if (maxDiscount > 0) {
                    discountStr += " (max " + Utils::formatCurrency(maxDiscount) + ")";
                }
            } else {
                discountStr = Utils::formatCurrency(discountValue);
            }
            
            std::vector<std::string> row = {
                couponCode,
                description.substr(0, 28),
                discountStr,
                Utils::formatCurrency(minPurchase),
                validUntil
            };
            Utils::printTableRow(row, widths);
        }
        
        if (count == 0) {
            UI::printWarning("No active coupons available at this time.");
        } else {
            UI::printCentered("Total: " + std::to_string(count) + " active coupons");
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Error displaying coupons" << std::endl;
    }
}

bool SalesModule::checkout(int customerId, PaymentMethod method, double paymentAmount) {
    try {
        if (!currentUser) {
            UI::printError("No user logged in");
            return false;
        }
        
        if (cart.empty()) {
            UI::printError("Cart is empty");
            return false;
        }
        
        if (paymentAmount < currentSale.getTotalAmount()) {
            UI::printError("Insufficient payment. Required: " +
                      Utils::formatCurrency(currentSale.getTotalAmount()) +
                      ", Provided: " + Utils::formatCurrency(paymentAmount));
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Re-validate stock before checkout to prevent race conditions
        // Stock may have changed while items were sitting in cart
        InventoryManager invManager(currentUser);
        for (const auto& item : cart) {
            if (!item || !item->product) {
                UI::printError("Invalid cart item detected");
                return false;
            }
            
            if (item->quantity <= 0) {
                UI::printError("Invalid quantity in cart item");
                return false;
            }
            
            // Fetch current stock from database
            auto currentProduct = invManager.getProductById(item->product->getProductId());
            if (!currentProduct) {
                UI::printError("Product no longer exists: " + item->product->getProductName());
                return false;
            }
            
            if (!currentProduct->getIsActive()) {
                UI::printError("Product is no longer active: " + item->product->getProductName());
                return false;
            }
            
            if (currentProduct->getStockQuantity() < item->quantity) {
                UI::printError("Insufficient stock for: " + item->product->getProductName() + 
                          " (Available: " + std::to_string(currentProduct->getStockQuantity()) + 
                          ", Requested: " + std::to_string(item->quantity) + ")");
                return false;
            }
            
            // Refresh cart item with latest product data
            item->product = std::move(currentProduct);
            item->calculateTotals();
        }
        
        // Recalculate totals with updated product prices
        calculateCartTotals();
        
        // Validate payment amount matches recalculated total
        if (paymentAmount < currentSale.getTotalAmount()) {
            UI::printError("Insufficient payment. Required: " +
                      Utils::formatCurrency(currentSale.getTotalAmount()) +
                      ", Provided: " + Utils::formatCurrency(paymentAmount));
            return false;
        }
        
        // Re-validate coupon if one was applied
        if (currentSale.getDiscountType() == DiscountType::COUPON) {
            double dummyValue;
            DiscountType dummyType;
            if (!validateCoupon(currentSale.getDiscountValue(), dummyValue, dummyType)) {
                UI::printError("Coupon is no longer valid. Please remove it and try again.");
                return false;
            }
        }
        
        // Start database transaction
        try {
            db->beginTransaction();
            
            // Create unique sale number
            std::string saleNumber = generateSaleNumber();
            currentSale.setSaleNumber(saleNumber);
            currentSale.setUserId(currentUser->getUserId());
            currentSale.setPaymentMethod(method);
            currentSale.setPaymentAmount(paymentAmount);
            currentSale.setChangeAmount(paymentAmount - currentSale.getTotalAmount());
            
            // Calculate loyalty points (1 point per configured ratio)
            int loyaltyPoints = static_cast<int>(currentSale.getTotalAmount() / BusinessConstants::LOYALTY_POINTS_RATIO);
            currentSale.setLoyaltyPoints(loyaltyPoints);
            
            // Insert sale record
            std::string paymentMethodStr;
            switch (method) {
                case PaymentMethod::CASH: paymentMethodStr = "CASH"; break;
                case PaymentMethod::CARD: paymentMethodStr = "CARD"; break;
                case PaymentMethod::MOBILE: paymentMethodStr = "MOBILE"; break;
                case PaymentMethod::BANK_TRANSFER: paymentMethodStr = "BANK_TRANSFER"; break;
                default: paymentMethodStr = "CASH"; break;
            }
            
            std::string discountTypeStr = "NONE";
            if (currentSale.getDiscountType() == DiscountType::PERCENTAGE) discountTypeStr = "PERCENTAGE";
            else if (currentSale.getDiscountType() == DiscountType::FIXED) discountTypeStr = "FIXED";
            else if (currentSale.getDiscountType() == DiscountType::COUPON) discountTypeStr = "COUPON";
            
            // Update query to include customer_id
            std::string saleQuery = "INSERT INTO sales (customer_id, sale_number, user_id, subtotal, "
                                   "discount_amount, discount_type, discount_value, tax_amount, "
                                   "total_amount, payment_method, payment_amount, change_amount, "
                                   "loyalty_points_earned) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)";
            
            auto salePstmt = db->prepareStatement(saleQuery);
            if (!salePstmt) {
                throw std::runtime_error("Failed to prepare sale statement");
            }
            
            // Set customer_id (NULL if 0)
            if (customerId > 0) {
                salePstmt->setInt(1, customerId);
            } else {
                salePstmt->setNull(1, 0);
            }
            salePstmt->setString(2, saleNumber);
            salePstmt->setInt(3, currentSale.getUserId());
            salePstmt->setDouble(4, currentSale.getSubtotal());
            salePstmt->setDouble(5, currentSale.getDiscountAmount());
            salePstmt->setString(6, discountTypeStr);
            salePstmt->setString(7, currentSale.getDiscountValue());
            salePstmt->setDouble(8, currentSale.getTaxAmount());
            salePstmt->setDouble(9, currentSale.getTotalAmount());
            salePstmt->setString(10, paymentMethodStr);
            salePstmt->setDouble(11, paymentAmount);
            salePstmt->setDouble(12, currentSale.getChangeAmount());
            salePstmt->setInt(13, loyaltyPoints);
            
            salePstmt->executeUpdate();
            
            // Get sale ID
            int saleId = 0;
            auto idRes = db->executeQuery("SELECT LAST_INSERT_ID() as id");
            if (idRes && idRes->next()) {
                saleId = idRes->getInt("id");
            } else {
                throw std::runtime_error("Failed to get sale ID");
            }
            
            // Save sale items and update inventory
            // Stock was already checked, but check again just to be safe
            for (const auto& item : cart) {
                if (!item || !item->product) {
                    throw std::runtime_error("Invalid cart item during checkout");
                }
                
                if (item->quantity <= 0) {
                    throw std::runtime_error("Invalid quantity in cart item");
                }
                
                // Insert sale item
                std::string itemQuery = "INSERT INTO sale_items (sale_id, product_id, quantity, "
                                       "unit_price, subtotal, tax_amount, total) "
                                       "VALUES (?, ?, ?, ?, ?, ?, ?)";
                
                auto itemPstmt = db->prepareStatement(itemQuery);
                if (!itemPstmt) {
                    throw std::runtime_error("Failed to prepare sale item statement");
                }
                
                itemPstmt->setInt(1, saleId);
                itemPstmt->setInt(2, item->product->getProductId());
                itemPstmt->setInt(3, item->quantity);
                itemPstmt->setDouble(4, item->product->getPrice());
                itemPstmt->setDouble(5, item->subtotal);
                itemPstmt->setDouble(6, item->taxAmount);
                itemPstmt->setDouble(7, item->total);
                
                itemPstmt->executeUpdate();
                
                // Update inventory
                if (!invManager.updateStock(item->product->getProductId(), 
                                           -item->quantity, 
                                           TransactionType::SALE, 
                                           "Sale #" + saleNumber)) {
                    throw std::runtime_error("Failed to update inventory");
                }
            }
            
            // Update coupon usage if applicable
            if (currentSale.getDiscountType() == DiscountType::COUPON) {
                std::string updateCoupon = "UPDATE coupons SET times_used = times_used + 1 "
                                          "WHERE coupon_code = ?";
                auto couponStmt = db->prepareStatement(updateCoupon);
                if (couponStmt) {
                    couponStmt->setString(1, currentSale.getDiscountValue());
                    couponStmt->executeUpdate();
                }
            }
            
            // UPDATE CUSTOMER: total_purchases, loyalty_points, last_purchase_date
            if (customerId > 0) {
                // Update customer totals
                std::string updateCustomerQuery = 
                    "UPDATE customers SET "
                    "total_purchases = total_purchases + ?, "
                    "loyalty_points = loyalty_points + ?, "
                    "last_purchase_date = CURDATE() "
                    "WHERE customer_id = ?";
                
                auto custStmt = db->prepareStatement(updateCustomerQuery);
                if (custStmt) {
                    custStmt->setDouble(1, currentSale.getTotalAmount());
                    custStmt->setInt(2, loyaltyPoints);
                    custStmt->setInt(3, customerId);
                    custStmt->executeUpdate();
                }
                
                // Insert loyalty points transaction record
                std::string loyaltyQuery = 
                    "INSERT INTO loyalty_points (customer_id, points, transaction_type, sale_id, notes) "
                    "VALUES (?, ?, 'EARNED', ?, ?)";
                
                auto loyaltyStmt = db->prepareStatement(loyaltyQuery);
                if (loyaltyStmt) {
                    loyaltyStmt->setInt(1, customerId);
                    loyaltyStmt->setInt(2, loyaltyPoints);
                    loyaltyStmt->setInt(3, saleId);
                    loyaltyStmt->setString(4, "Earned from sale #" + saleNumber);
                    loyaltyStmt->executeUpdate();
                }
            }
            
            // Commit transaction
            db->commit();
            
            std::cout << "\n";
            UI::printSuccess("SALE COMPLETED SUCCESSFULLY!");
            UI::printCentered("Sale Number: " + saleNumber);
            UI::printCentered("Change: " + Utils::formatCurrency(currentSale.getChangeAmount()));
            UI::printCentered("Loyalty Points Earned: " + std::to_string(loyaltyPoints));
            
            // Print receipt
            printReceipt(saleId);
            
            // Clear cart
            clearCart();
            
            return true;
            
        } catch (const std::exception& e) {
            db->rollback();
            UI::printError("Transaction failed: " + std::string(e.what()));
            std::cerr << "Transaction rollback: " << e.what() << std::endl; // Log for debugging
            return false;
        }
        
    } catch (const std::exception& e) {
        UI::printError("Error during checkout: " + std::string(e.what()));
        std::cerr << "Checkout error: " << e.what() << std::endl; // Log for debugging
        return false;
    } catch (...) {
        UI::printError("Unknown error during checkout. Please try again.");
        std::cerr << "Unknown checkout error" << std::endl; // Log for debugging
        return false;
    }
}

void SalesModule::printReceipt(int saleId) {
    try {
        Config* config = Config::getInstance();
        if (!config) return;
        
        std::cout << "\n";
        UI::printLine('=', 40);
        UI::printCentered(config->COMPANY_NAME, UI::COLOR_BRIGHT_CYAN);
        UI::printCentered("SALES RECEIPT", UI::COLOR_BRIGHT_CYAN);
        UI::printLine('=', 40);
        UI::printCentered("Sale Number: " + currentSale.getSaleNumber(), UI::COLOR_BRIGHT_CYAN);
        UI::printCentered("Date: " + Utils::getCurrentDateTime(), UI::COLOR_BRIGHT_CYAN);
        UI::printCentered("Cashier: " + currentUser->getFullName(), UI::COLOR_BRIGHT_CYAN);
        UI::printLine('=', 40);
        
        for (const auto& item : cart) {
            if (!item || !item->product) continue;
            
            UI::printCentered(item->product->getProductName());
            std::string itemLine = std::to_string(item->quantity) + " x " 
                      + Utils::formatCurrency(item->product->getPrice())
                      + " = " + Utils::formatCurrency(item->total);
            UI::printCentered(itemLine);
        }
        
        UI::printLine('=', 40);
        std::string subtotalLine = "Subtotal: " + Utils::formatCurrency(currentSale.getSubtotal());
        UI::printCentered(subtotalLine);
        
        if (currentSale.getDiscountAmount() > 0) {
            std::string discountLine = "Discount: -" + Utils::formatCurrency(currentSale.getDiscountAmount());
            UI::printCentered(discountLine);
        }
        
        std::string taxLine = "Tax: " + Utils::formatCurrency(currentSale.getTaxAmount());
        UI::printCentered(taxLine);
        UI::printLine('=', 40);
        std::string totalLine = "TOTAL: " + Utils::formatCurrency(currentSale.getTotalAmount());
        UI::printCentered(totalLine, UI::COLOR_BRIGHT_GREEN + UI::COLOR_BOLD);
        std::string paymentLine = "Payment: " + Utils::formatCurrency(currentSale.getPaymentAmount());
        UI::printCentered(paymentLine);
        std::string changeLine = "Change: " + Utils::formatCurrency(currentSale.getChangeAmount());
        UI::printCentered(changeLine);
        UI::printLine('=', 40);
        std::string pointsLine = "Loyalty Points Earned: " + std::to_string(currentSale.getLoyaltyPoints());
        UI::printCentered(pointsLine);
        
        // Show total loyalty points if customer is registered
        if (currentSale.getCustomerId() > 0) {
            try {
                Database* db = Database::getInstance();
                std::string query = "SELECT loyalty_points FROM customers WHERE customer_id = ?";
                auto stmt = db->prepareStatement(query);
                stmt->setInt(1, currentSale.getCustomerId());
                auto result = stmt->executeQuery();
                
                if (result && result->next()) {
                    int totalPoints = result->getInt("loyalty_points");
                    std::string totalPointsLine = "Total Loyalty Points: " + std::to_string(totalPoints) + " pts";
                    UI::printCentered(totalPointsLine);
                }
            } catch (const std::exception&) {
                // Silently fail if can't fetch points (unused variable removed)
            }
        }
        
        UI::printLine('=', 40);
        UI::printCentered("Thank you for shopping with us!", UI::COLOR_BRIGHT_CYAN);
        UI::printLine('=', 40);
        std::cout << "\n";
        
        // Save receipt to file
        // Create receipts directory if it doesn't exist
        #ifdef _WIN32
            _mkdir("receipts");
        #else
            mkdir("receipts", 0755);
        #endif
        
        std::string filename = "receipts/receipt_" + currentSale.getSaleNumber() + ".txt";
        std::ofstream receiptFile(filename);
        
        // Show receipt save notification
        std::cout << UI::getLeftPadding(50) << UI::COLOR_BRIGHT_GREEN 
                  << "[✓] Receipt automatically saved: " << filename << UI::COLOR_RESET << std::endl;
        
        if (receiptFile.is_open()) {
            // Write receipt content to file
            receiptFile << "========================================\n";
            receiptFile << "      " << config->COMPANY_NAME << "\n";
            receiptFile << "           SALES RECEIPT\n";
            receiptFile << "========================================\n";
            receiptFile << "Sale Number: " << currentSale.getSaleNumber() << "\n";
            receiptFile << "Date: " << Utils::getCurrentDateTime() << "\n";
            receiptFile << "Cashier: " << currentUser->getFullName() << "\n";
            receiptFile << "========================================\n";
            
            for (const auto& item : cart) {
                if (!item || !item->product) continue;
                receiptFile << item->product->getProductName() << "\n";
                receiptFile << "  " << item->quantity << " x " 
                           << Utils::formatCurrency(item->product->getPrice())
                           << " = " << Utils::formatCurrency(item->total) << "\n";
            }
            
            receiptFile << "========================================\n";
            receiptFile << "Subtotal:     " << Utils::formatCurrency(currentSale.getSubtotal()) << "\n";
            
            if (currentSale.getDiscountAmount() > 0) {
                receiptFile << "Discount:     -" << Utils::formatCurrency(currentSale.getDiscountAmount()) << "\n";
            }
            
            receiptFile << "Tax:          " << Utils::formatCurrency(currentSale.getTaxAmount()) << "\n";
            receiptFile << "========================================\n";
            receiptFile << "TOTAL:        " << Utils::formatCurrency(currentSale.getTotalAmount()) << "\n";
            receiptFile << "Payment:      " << Utils::formatCurrency(currentSale.getPaymentAmount()) << "\n";
            receiptFile << "Change:       " << Utils::formatCurrency(currentSale.getChangeAmount()) << "\n";
            receiptFile << "========================================\n";
            receiptFile << "Loyalty Points Earned: " << currentSale.getLoyaltyPoints() << "\n";
            
            // Show total loyalty points if customer is registered
            if (currentSale.getCustomerId() > 0) {
                try {
                    Database* db = Database::getInstance();
                    std::string query = "SELECT loyalty_points FROM customers WHERE customer_id = ?";
                    auto stmt = db->prepareStatement(query);
                    stmt->setInt(1, currentSale.getCustomerId());
                    auto result = stmt->executeQuery();
                    
                    if (result && result->next()) {
                        int totalPoints = result->getInt("loyalty_points");
                        receiptFile << "Total Loyalty Points:  " << totalPoints << " pts\n";
                    }
                } catch (...) {
                    // Ignore if can't fetch
                }
            }
            
            receiptFile << "========================================\n";
            receiptFile << "     Thank you for shopping with us!\n";
            receiptFile << "========================================\n";
            receiptFile.close();
            
            std::cout << "[OK] Receipt saved to: " << filename << std::endl;
        } else {
            std::cerr << "[!] Warning: Could not save receipt file" << std::endl;
        }
        
    } catch (...) {
        std::cerr << "Error printing receipt" << std::endl;
    }
}

std::string SalesModule::generateSaleNumber() {
    try {
        std::time_t now = std::time(nullptr);
        std::tm ltm_buf;
        std::tm* ltm = nullptr;
        
        #ifdef _WIN32
            localtime_s(&ltm_buf, &now);
            ltm = &ltm_buf;
        #else
            ltm = std::localtime(&now);
        #endif
        
        if (!ltm) return "SALE000000";
        
        std::ostringstream oss;
        oss << "SALE" 
            << std::setfill('0')
            << std::setw(4) << (1900 + ltm->tm_year)
            << std::setw(2) << (1 + ltm->tm_mon)
            << std::setw(2) << ltm->tm_mday
            << std::setw(2) << ltm->tm_hour
            << std::setw(2) << ltm->tm_min
            << std::setw(2) << ltm->tm_sec;
        
        return oss.str();
        
    } catch (...) {
        return "SALE" + Utils::generateRandomString(10);
    }
}

double SalesModule::getSubtotal() const {
    return currentSale.getSubtotal();
}

double SalesModule::getTaxAmount() const {
    return currentSale.getTaxAmount();
}

double SalesModule::getTotal() const {
    return currentSale.getTotalAmount();
}

double SalesModule::getDiscountAmount() const {
    return currentSale.getDiscountAmount();
}

const Sale& SalesModule::getCurrentSale() const {
    return currentSale;
}

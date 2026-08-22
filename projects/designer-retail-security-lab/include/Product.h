#ifndef PRODUCT_H
#define PRODUCT_H

#include <string>

// Product class - stores product info
class Product {
private:
    int productId;
    std::string barcode;
    std::string productName;
    std::string description;
    int categoryId;
    std::string categoryName;
    double price;
    double cost;
    int stockQuantity;
    int reorderLevel;
    std::string supplier;
    bool isActive;
    double taxRate;
    
public:
    Product();
    Product(int id, const std::string& barcode, const std::string& name,
            double price, int stock);
    
    // Getters
    int getProductId() const { return productId; }
    std::string getBarcode() const { return barcode; }
    std::string getProductName() const { return productName; }
    std::string getDescription() const { return description; }
    int getCategoryId() const { return categoryId; }
    std::string getCategoryName() const { return categoryName; }
    double getPrice() const { return price; }
    double getCost() const { return cost; }
    int getStockQuantity() const { return stockQuantity; }
    int getReorderLevel() const { return reorderLevel; }
    std::string getSupplier() const { return supplier; }
    bool getIsActive() const { return isActive; }
    double getTaxRate() const { return taxRate; }
    
    // Setters
    void setProductId(int id) { productId = id; }
    void setBarcode(const std::string& bc) { barcode = bc; }
    void setProductName(const std::string& name) { productName = name; }
    void setDescription(const std::string& desc) { description = desc; }
    void setCategoryId(int id) { categoryId = id; }
    void setCategoryName(const std::string& name) { categoryName = name; }
    void setPrice(double p) { price = p; }
    void setCost(double c) { cost = c; }
    void setStockQuantity(int qty) { stockQuantity = qty; }
    void setReorderLevel(int level) { reorderLevel = level; }
    void setSupplier(const std::string& sup) { supplier = sup; }
    void setIsActive(bool active) { isActive = active; }
    void setTaxRate(double rate) { taxRate = rate; }
    
    // Check if stock is below reorder level
    bool needsReorder() const;
    
    // Calculate profit margin percentage
    double getProfitMargin() const;
    
    // Show product info
    void display() const;
};

#endif // PRODUCT_H

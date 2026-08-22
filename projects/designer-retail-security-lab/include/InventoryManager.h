#ifndef INVENTORY_MANAGER_H
#define INVENTORY_MANAGER_H

#include "Product.h"
#include "User.h"
#include "Database.h"
#include <vector>
#include <memory>

// Types of inventory transactions
enum class TransactionType {
    SALE,
    RESTOCK,
    ADJUSTMENT,
    AUDIT,
    RETURN
};

// Handles products, stock, inventory tracking
class InventoryManager {
private:
    Database* db;
    User* currentUser;
    
public:
    InventoryManager(User* user);
    ~InventoryManager();
    
    // Add new product to inventory
    bool addProduct(const std::string& barcode, const std::string& name,
                   const std::string& description, int categoryId,
                   double price, double cost, int initialStock,
                   int reorderLevel, const std::string& supplier);
    
    // Update existing product information
    bool updateProduct(int productId, const std::string& name,
                      const std::string& description, int categoryId,
                      double price, double cost, int reorderLevel,
                      const std::string& supplier);
    
    // Soft delete product (marks as inactive, preserves history)
    bool deleteProduct(int productId);
    
    // Retrieve product by ID
    std::unique_ptr<Product> getProductById(int productId);
    
    // Retrieve product by barcode
    std::unique_ptr<Product> getProductByBarcode(const std::string& barcode);
    
    // Search products by name or barcode
    std::vector<std::unique_ptr<Product>> searchProducts(const std::string& searchTerm);
    
    // Get all active products
    std::vector<std::unique_ptr<Product>> getAllProducts();
    
    // Get products that are low on stock
    std::vector<std::unique_ptr<Product>> getLowStockProducts();
    
    // Update stock (add or subtract)
    bool updateStock(int productId, int quantityChange, 
                    TransactionType type, const std::string& notes = "");
    
    // Add stock (restock)
    bool restockProduct(int productId, int quantity, const std::string& notes = "");
    
    // Set stock to specific amount (for corrections)
    bool adjustStock(int productId, int newQuantity, const std::string& notes);
    
    // Scan barcode and get product
    std::unique_ptr<Product> scanBarcode(const std::string& barcode);
    
    // Calculate total inventory value
    double getInventoryValue();
    
    // Show products in a table
    void displayProducts(const std::vector<std::unique_ptr<Product>>& products);
    
    // Show low stock warning
    void displayLowStockAlerts();
    
    // Show transaction history for a product
    void displayTransactionHistory(int productId, int limit = 20);
    
    // Show all categories
    void displayCategories();
};

#endif // INVENTORY_MANAGER_H

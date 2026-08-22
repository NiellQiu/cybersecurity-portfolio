#include "InventoryManager.h"
#include "Utils.h"
#include "Constants.h"
#include <iostream>
#include <iomanip>

InventoryManager::InventoryManager(User* user) : db(nullptr), currentUser(user) {
    try {
        db = Database::getInstance();
        if (!db) {
            UI::printError("Failed to get database instance");
        }
    } catch (const std::exception& e) {
        std::cerr << "Error initializing InventoryManager: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Unknown error initializing InventoryManager" << std::endl;
    }
}

InventoryManager::~InventoryManager() {
}

bool InventoryManager::addProduct(const std::string& barcode, const std::string& name,
                                 const std::string& description, int categoryId,
                                 double price, double cost, int initialStock,
                                 int reorderLevel, const std::string& supplier) {
    try {
        // Permission check
        if (!currentUser || !currentUser->hasPermission("manage_inventory")) {
            UI::printError("Permission denied");
            return false;
        }
        
        // Input validation
        if (!Utils::isValidBarcode(barcode)) {
            UI::printError("Invalid barcode format");
            return false;
        }
        
        if (name.empty() || name.length() > 200) {
            UI::printError("Product name must be 1-200 characters");
            return false;
        }
        
        if (categoryId <= 0) {
            UI::printError("Invalid category ID");
            return false;
        }
        
        if (price < BusinessConstants::MIN_PRODUCT_PRICE || price > BusinessConstants::MAX_PRODUCT_PRICE) {
            UI::printError("Price must be between " + Utils::formatCurrency(BusinessConstants::MIN_PRODUCT_PRICE) + 
                         " and " + Utils::formatCurrency(BusinessConstants::MAX_PRODUCT_PRICE));
            return false;
        }
        
        if (cost < 0.0 || cost > price) {
            UI::printError("Cost cannot be negative or greater than price");
            return false;
        }
        
        if (initialStock < 0) {
            UI::printError("Initial stock cannot be negative");
            return false;
        }
        
        if (reorderLevel < 0) {
            UI::printError("Reorder level cannot be negative");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Check if barcode already exists
        std::string checkQuery = "SELECT COUNT(*) as count FROM products WHERE barcode = ?";
        auto checkStmt = db->prepareStatement(checkQuery);
        if (!checkStmt) {
            UI::printError("Failed to prepare statement");
            return false;
        }
        
        checkStmt->setString(1, barcode);
        std::unique_ptr<sql::ResultSet> res(checkStmt->executeQuery());
        
        if (res && res->next() && res->getInt("count") > 0) {
            UI::printError("Barcode already exists");
            return false;
        }
        
        // Insert product
        std::string query = "INSERT INTO products (barcode, product_name, description, "
                          "category_id, price, cost, stock_quantity, reorder_level, supplier) "
                          "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            UI::printError("Failed to prepare insert statement");
            return false;
        }
        
        pstmt->setString(1, barcode);
        pstmt->setString(2, name);
        pstmt->setString(3, description);
        pstmt->setInt(4, categoryId);
        pstmt->setDouble(5, price);
        pstmt->setDouble(6, cost);
        pstmt->setInt(7, initialStock);
        pstmt->setInt(8, reorderLevel);
        pstmt->setString(9, supplier);
        
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("Product added successfully!");
            
            // Log initial stock if any (NO NEED TO UPDATE STOCK - already set in INSERT!)
            if (initialStock > 0) {
                int productId = 0;
                auto idRes = db->executeQuery("SELECT LAST_INSERT_ID() as id");
                if (idRes && idRes->next()) {
                    productId = idRes->getInt("id");
                    // Record transaction for audit trail (but stock already set correctly in INSERT)
                    try {
                        std::string logQuery = "INSERT INTO inventory_transactions "
                                             "(product_id, transaction_type, quantity, previous_quantity, "
                                             "new_quantity, user_id, notes) VALUES (?, ?, ?, ?, ?, ?, ?)";
                        
                        auto logStmt = db->prepareStatement(logQuery);
                        if (logStmt && currentUser) {
                            logStmt->setInt(1, productId);
                            logStmt->setString(2, "RESTOCK");
                            logStmt->setInt(3, initialStock);
                            logStmt->setInt(4, 0);  // Previous was 0
                            logStmt->setInt(5, initialStock);  // New is initialStock
                            logStmt->setInt(6, currentUser->getUserId());
                            logStmt->setString(7, "Initial stock");
                            
                            logStmt->executeUpdate();
                        }
                    } catch (...) {
                        // Log failure is non-critical
                    }
                }
            }
            
            return true;
        }
        
        UI::printError("Failed to add product");
        return false;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error adding product: " << e.what() << std::endl;
        return false;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        return false;
    } catch (const std::exception& e) {
        std::cerr << "Error adding product: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Unknown error adding product" << std::endl;
        return false;
    }
}

bool InventoryManager::updateProduct(int productId, const std::string& name,
                                    const std::string& description, int categoryId,
                                    double price, double cost, int reorderLevel,
                                    const std::string& supplier) {
    try {
        if (!currentUser || !currentUser->hasPermission("manage_inventory")) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (productId <= 0) {
            UI::printError("Invalid product ID");
            return false;
        }
        
        if (name.empty() || name.length() > 200) {
            UI::printError("Invalid product name");
            return false;
        }
        
        if (price <= 0.0 || price > 999999.99) {
            UI::printError("Invalid price");
            return false;
        }
        
        if (cost < 0.0 || cost > price) {
            UI::printError("Invalid cost");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        std::string query = "UPDATE products SET product_name = ?, description = ?, "
                          "category_id = ?, price = ?, cost = ?, reorder_level = ?, "
                          "supplier = ? WHERE product_id = ?";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setString(1, name);
        pstmt->setString(2, description);
        pstmt->setInt(3, categoryId);
        pstmt->setDouble(4, price);
        pstmt->setDouble(5, cost);
        pstmt->setInt(6, reorderLevel);
        pstmt->setString(7, supplier);
        pstmt->setInt(8, productId);
        
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("Product updated successfully!");
            return true;
        }
        
        UI::printError("Product not found");
        return false;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error updating product" << std::endl;
        return false;
    }
}

bool InventoryManager::deleteProduct(int productId) {
    try {
        if (!currentUser || !currentUser->hasPermission("manage_inventory")) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (productId <= 0) {
            UI::printError("Invalid product ID");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // HARD DELETE - permanently removes product from database
        // WARNING: This will cascade delete all related records (sales_items, inventory_transactions, etc.)
        std::string query = "DELETE FROM products WHERE product_id = ?";
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return false;
        }
        
        pstmt->setInt(1, productId);
        int result = pstmt->executeUpdate();
        
        if (result > 0) {
            UI::printSuccess("Product permanently deleted from system!");
            return true;
        }
        
        UI::printError("Product not found");
        return false;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error deleting product" << std::endl;
        return false;
    }
}

std::unique_ptr<Product> InventoryManager::getProductById(int productId) {
    try {
        if (productId <= 0) {
            return nullptr;
        }
        
        if (!db || !db->isConnected()) {
            return nullptr;
        }
        
        std::string query = "SELECT p.*, c.category_name, c.tax_rate "
                          "FROM products p "
                          "LEFT JOIN categories c ON p.category_id = c.category_id "
                          "WHERE p.product_id = ? AND p.is_active = TRUE";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return nullptr;
        }
        
        pstmt->setInt(1, productId);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res || !res->next()) {
            return nullptr;
        }
        
        auto product = std::make_unique<Product>();
        product->setProductId(res->getInt("product_id"));
        product->setBarcode(res->getString("barcode"));
        product->setProductName(res->getString("product_name"));
        product->setDescription(res->getString("description"));
        product->setCategoryId(res->getInt("category_id"));
        product->setCategoryName(res->getString("category_name"));
        product->setPrice(res->getDouble("price"));
        product->setCost(res->getDouble("cost"));
        product->setStockQuantity(res->getInt("stock_quantity"));
        product->setReorderLevel(res->getInt("reorder_level"));
        product->setSupplier(res->getString("supplier"));
        product->setIsActive(res->getBoolean("is_active"));
        product->setTaxRate(res->getDouble("tax_rate"));
        
        return product;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return nullptr;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        return nullptr;
    } catch (...) {
        return nullptr;
    }
}

std::unique_ptr<Product> InventoryManager::getProductByBarcode(const std::string& barcode) {
    try {
        if (!Utils::isValidBarcode(barcode)) {
            return nullptr;
        }
        
        if (!db || !db->isConnected()) {
            return nullptr;
        }
        
        std::string query = "SELECT p.*, c.category_name, c.tax_rate "
                          "FROM products p "
                          "LEFT JOIN categories c ON p.category_id = c.category_id "
                          "WHERE p.barcode = ? AND p.is_active = TRUE";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return nullptr;
        }
        
        pstmt->setString(1, barcode);
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res || !res->next()) {
            return nullptr;
        }
        
        auto product = std::make_unique<Product>();
        product->setProductId(res->getInt("product_id"));
        product->setBarcode(res->getString("barcode"));
        product->setProductName(res->getString("product_name"));
        product->setDescription(res->getString("description"));
        product->setCategoryId(res->getInt("category_id"));
        product->setCategoryName(res->getString("category_name"));
        product->setPrice(res->getDouble("price"));
        product->setCost(res->getDouble("cost"));
        product->setStockQuantity(res->getInt("stock_quantity"));
        product->setReorderLevel(res->getInt("reorder_level"));
        product->setSupplier(res->getString("supplier"));
        product->setIsActive(res->getBoolean("is_active"));
        product->setTaxRate(res->getDouble("tax_rate"));
        
        return product;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return nullptr;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        return nullptr;
    } catch (...) {
        return nullptr;
    }
}

std::vector<std::unique_ptr<Product>> InventoryManager::searchProducts(const std::string& searchTerm) {
    std::vector<std::unique_ptr<Product>> products;
    
    try {
        if (searchTerm.empty() || !db || !db->isConnected()) {
            return products;
        }
        
        std::string query = "SELECT p.*, c.category_name, c.tax_rate "
                          "FROM products p "
                          "LEFT JOIN categories c ON p.category_id = c.category_id "
                          "WHERE (p.product_name LIKE ? OR p.barcode LIKE ?) "
                          "AND p.is_active = TRUE "
                          "ORDER BY p.product_id ASC LIMIT " + std::to_string(BusinessConstants::MAX_SEARCH_RESULTS);
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return products;
        }
        
        std::string searchPattern = "%" + searchTerm + "%";
        pstmt->setString(1, searchPattern);
        pstmt->setString(2, searchPattern);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        while (res && res->next()) {
            auto product = std::make_unique<Product>();
            product->setProductId(res->getInt("product_id"));
            product->setBarcode(res->getString("barcode"));
            product->setProductName(res->getString("product_name"));
            product->setDescription(res->getString("description"));
            product->setCategoryId(res->getInt("category_id"));
            product->setCategoryName(res->getString("category_name"));
            product->setPrice(res->getDouble("price"));
            product->setCost(res->getDouble("cost"));
            product->setStockQuantity(res->getInt("stock_quantity"));
            product->setReorderLevel(res->getInt("reorder_level"));
            product->setSupplier(res->getString("supplier"));
            product->setIsActive(res->getBoolean("is_active"));
            product->setTaxRate(res->getDouble("tax_rate"));
            
            products.push_back(std::move(product));
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        products.clear();
    } catch (...) {
        std::cerr << "Error searching products" << std::endl;
    }
    
    return products;
}

std::vector<std::unique_ptr<Product>> InventoryManager::getAllProducts() {
    std::vector<std::unique_ptr<Product>> products;
    
    try {
        if (!db || !db->isConnected()) {
            return products;
        }
        
        std::string query = "SELECT p.*, c.category_name, c.tax_rate "
                          "FROM products p "
                          "LEFT JOIN categories c ON p.category_id = c.category_id "
                          "WHERE p.is_active = TRUE "
                          "ORDER BY p.product_id ASC LIMIT " + std::to_string(BusinessConstants::MAX_PRODUCTS_DISPLAY);
        
        auto res = db->executeQuery(query);
        
        while (res && res->next()) {
            auto product = std::make_unique<Product>();
            product->setProductId(res->getInt("product_id"));
            product->setBarcode(res->getString("barcode"));
            product->setProductName(res->getString("product_name"));
            product->setDescription(res->getString("description"));
            product->setCategoryId(res->getInt("category_id"));
            product->setCategoryName(res->getString("category_name"));
            product->setPrice(res->getDouble("price"));
            product->setCost(res->getDouble("cost"));
            product->setStockQuantity(res->getInt("stock_quantity"));
            product->setReorderLevel(res->getInt("reorder_level"));
            product->setSupplier(res->getString("supplier"));
            product->setIsActive(res->getBoolean("is_active"));
            product->setTaxRate(res->getDouble("tax_rate"));
            
            products.push_back(std::move(product));
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        products.clear();
    } catch (...) {
        std::cerr << "Error getting products" << std::endl;
    }
    
    return products;
}

std::vector<std::unique_ptr<Product>> InventoryManager::getLowStockProducts() {
    std::vector<std::unique_ptr<Product>> products;
    
    try {
        if (!db || !db->isConnected()) {
            return products;
        }
        
        std::string query = "SELECT p.*, c.category_name, c.tax_rate "
                          "FROM products p "
                          "LEFT JOIN categories c ON p.category_id = c.category_id "
                          "WHERE p.stock_quantity <= p.reorder_level "
                          "AND p.is_active = TRUE "
                          "ORDER BY p.product_id ASC";
        
        auto res = db->executeQuery(query);
        
        while (res && res->next()) {
            auto product = std::make_unique<Product>();
            product->setProductId(res->getInt("product_id"));
            product->setBarcode(res->getString("barcode"));
            product->setProductName(res->getString("product_name"));
            product->setDescription(res->getString("description"));
            product->setCategoryId(res->getInt("category_id"));
            product->setCategoryName(res->getString("category_name"));
            product->setPrice(res->getDouble("price"));
            product->setCost(res->getDouble("cost"));
            product->setStockQuantity(res->getInt("stock_quantity"));
            product->setReorderLevel(res->getInt("reorder_level"));
            product->setSupplier(res->getString("supplier"));
            product->setIsActive(res->getBoolean("is_active"));
            product->setTaxRate(res->getDouble("tax_rate"));
            
            products.push_back(std::move(product));
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (const std::bad_alloc& e) {
        std::cerr << "Memory allocation error: " << e.what() << std::endl;
        products.clear();
    } catch (...) {
        std::cerr << "Error getting low stock products" << std::endl;
    }
    
    return products;
}

bool InventoryManager::updateStock(int productId, int quantityChange,
                                  TransactionType type, const std::string& notes) {
    try {
        if (!currentUser || !currentUser->hasPermission("manage_inventory")) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (productId <= 0) {
            UI::printError("Invalid product ID");
            return false;
        }
        
        if (quantityChange == 0) {
            UI::printError("Quantity change cannot be zero");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return false;
        }
        
        // Get current stock
        std::string getQuery = "SELECT stock_quantity FROM products WHERE product_id = ?";
        auto getStmt = db->prepareStatement(getQuery);
        if (!getStmt) {
            return false;
        }
        
        getStmt->setInt(1, productId);
        std::unique_ptr<sql::ResultSet> res(getStmt->executeQuery());
        
        if (!res || !res->next()) {
            UI::printError("Product not found");
            return false;
        }
        
        int currentStock = res->getInt("stock_quantity");
        int newStock = currentStock + quantityChange;
        
        // Prevent negative stock
        if (newStock < 0) {
            UI::printError("Insufficient stock. Current: " + std::to_string(currentStock) + 
                      ", Requested: " + std::to_string(-quantityChange));
            return false;
        }
        
        // Update stock
        std::string updateQuery = "UPDATE products SET stock_quantity = ? WHERE product_id = ?";
        auto updateStmt = db->prepareStatement(updateQuery);
        if (!updateStmt) {
            return false;
        }
        
        updateStmt->setInt(1, newStock);
        updateStmt->setInt(2, productId);
        
        int result = updateStmt->executeUpdate();
        
        if (result <= 0) {
            UI::printError("Failed to update stock");
            return false;
        }
        
        // Log transaction
        std::string typeStr;
        switch (type) {
            case TransactionType::SALE: typeStr = "SALE"; break;
            case TransactionType::RESTOCK: typeStr = "RESTOCK"; break;
            case TransactionType::ADJUSTMENT: typeStr = "ADJUSTMENT"; break;
            case TransactionType::AUDIT: typeStr = "AUDIT"; break;
            case TransactionType::RETURN: typeStr = "RETURN"; break;
            default: typeStr = "ADJUSTMENT"; break;
        }
        
        std::string logQuery = "INSERT INTO inventory_transactions "
                             "(product_id, transaction_type, quantity, previous_quantity, "
                             "new_quantity, user_id, notes) VALUES (?, ?, ?, ?, ?, ?, ?)";
        
        auto logStmt = db->prepareStatement(logQuery);
        if (logStmt && currentUser) {
            logStmt->setInt(1, productId);
            logStmt->setString(2, typeStr);
            logStmt->setInt(3, quantityChange);
            logStmt->setInt(4, currentStock);
            logStmt->setInt(5, newStock);
            logStmt->setInt(6, currentUser->getUserId());
            logStmt->setString(7, notes);
            
            logStmt->executeUpdate();
        }
        
        return true;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error updating stock: " << e.what() << std::endl;
        return false;
    } catch (...) {
        std::cerr << "Error updating stock" << std::endl;
        return false;
    }
}

bool InventoryManager::restockProduct(int productId, int quantity, const std::string& notes) {
    try {
        if (!currentUser || !currentUser->hasPermission("manage_inventory")) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (productId <= 0) {
            UI::printError("Invalid product ID");
            return false;
        }
        
        if (quantity <= 0) {
            UI::printError("Restock quantity must be positive");
            return false;
        }
        
        return updateStock(productId, quantity, TransactionType::RESTOCK, notes);
        
    } catch (...) {
        return false;
    }
}

bool InventoryManager::adjustStock(int productId, int newQuantity, const std::string& notes) {
    try {
        if (!currentUser || !currentUser->hasPermission("manage_inventory")) {
            UI::printError("Permission denied");
            return false;
        }
        
        if (newQuantity < 0) {
            UI::printError("Stock quantity cannot be negative");
            return false;
        }
        
        if (productId <= 0) {
            UI::printError("Invalid product ID");
            return false;
        }
        
        if (!db || !db->isConnected()) {
            return false;
        }
        
        // Get current stock
        std::string getQuery = "SELECT stock_quantity FROM products WHERE product_id = ?";
        auto getStmt = db->prepareStatement(getQuery);
        if (!getStmt) {
            return false;
        }
        
        getStmt->setInt(1, productId);
        std::unique_ptr<sql::ResultSet> res(getStmt->executeQuery());
        
        if (!res || !res->next()) {
            UI::printError("Product not found");
            return false;
        }
        
        int currentStock = res->getInt("stock_quantity");
        int difference = newQuantity - currentStock;
        
        return updateStock(productId, difference, TransactionType::ADJUSTMENT, notes);
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return false;
    } catch (...) {
        return false;
    }
}

std::unique_ptr<Product> InventoryManager::scanBarcode(const std::string& barcode) {
    try {
        UI::printInfo("Scanning barcode: " + barcode);
        return getProductByBarcode(barcode);
    } catch (...) {
        std::cerr << "Error scanning barcode" << std::endl;
        return nullptr;
    }
}

double InventoryManager::getInventoryValue() {
    try {
        if (!db || !db->isConnected()) {
            return 0.0;
        }
        
        std::string query = "SELECT SUM(price * stock_quantity) as total_value "
                          "FROM products WHERE is_active = TRUE";
        
        auto res = db->executeQuery(query);
        
        if (res && res->next()) {
            return res->getDouble("total_value");
        }
        
        return 0.0;
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
        return 0.0;
    } catch (...) {
        return 0.0;
    }
}

void InventoryManager::displayProducts(const std::vector<std::unique_ptr<Product>>& products) {
    try {
        if (products.empty()) {
            UI::printWarning("No products found.");
            return;
        }
        
        std::vector<std::string> headers = {"ID", "Barcode", "Name", "Category", "Price", "Stock", "Status"};
        std::vector<int> widths = {5, 13, 26, 13, 10, 8, 10};
        
        UI::printHeaderForTable("PRODUCT LIST", widths);
        Utils::printTableHeader(headers, widths);
        
        int displayId = 1; // Sequential ID: 1, 2, 3... (auto-refreshes when products are deleted)
        for (const auto& product : products) {
            if (!product) continue;
            
            int stock = product->getStockQuantity();
            std::string status;
            
            // Show stock status
            if (stock < 0) {
                status = "[ERROR]";  // Should NEVER happen with validation
            } else if (stock == 0) {
                status = "[OUT]";
            } else if (product->needsReorder()) {
                status = "[LOW]";
            } else {
                status = "[OK]";
            }
            
            std::vector<std::string> row = {
                std::to_string(displayId++), // Sequential ID (database ID hidden)
                product->getBarcode(),
                product->getProductName(),
                product->getCategoryName(),
                Utils::formatCurrency(product->getPrice()),
                std::to_string(stock >= 0 ? stock : 0),  // Force display as 0 if somehow negative
                status
            };
            
            Utils::printTableRow(row, widths);
        }
        
        Utils::printSeparator(widths);
        UI::printCentered("Total products: " + std::to_string(products.size()));
        
    } catch (...) {
        std::cerr << "Error displaying products" << std::endl;
    }
}

void InventoryManager::displayLowStockAlerts() {
    try {
        auto lowStockProducts = getLowStockProducts();
        
        if (lowStockProducts.empty()) {
            UI::printSuccess("All products are well-stocked! No low stock alerts.");
            return;
        }
        
        Utils::clearScreen();
        std::cout << "\n";
        
        // Centered and colored low stock alert
        std::string leftPad = UI::getLeftPadding(60);
        std::cout << leftPad << UI::COLOR_BRIGHT_RED << UI::COLOR_BOLD 
                  << std::string(60, '=') << UI::COLOR_RESET << std::endl;
        std::cout << leftPad << UI::COLOR_BRIGHT_RED << UI::COLOR_BOLD 
                  << "  [!] LOW STOCK ALERT - IMMEDIATE ATTENTION REQUIRED" << UI::COLOR_RESET << std::endl;
        std::cout << leftPad << UI::COLOR_BRIGHT_RED << UI::COLOR_BOLD 
                  << std::string(60, '=') << UI::COLOR_RESET << std::endl;
        
        std::cout << leftPad << UI::COLOR_BRIGHT_YELLOW << "[*] " << lowStockProducts.size() 
                  << " product(s) are running low on stock!" << UI::COLOR_RESET << std::endl;
        std::cout << leftPad << UI::COLOR_BRIGHT_YELLOW << "[*] Please review and reorder inventory as needed." 
                  << UI::COLOR_RESET << "\n" << std::endl;
        
        displayProducts(lowStockProducts);
        
        std::cout << leftPad << UI::COLOR_BRIGHT_RED << std::string(60, '=') << UI::COLOR_RESET << std::endl;
        
    } catch (...) {
        UI::printError("Error displaying low stock alerts");
    }
}

void InventoryManager::displayTransactionHistory(int productId, int limit) {
    try {
        if (productId <= 0 || limit <= 0 || limit > 1000) {
            UI::printError("Invalid parameters");
            return;
        }
        
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return;
        }
        
        std::string query = "SELECT it.*, u.username "
                          "FROM inventory_transactions it "
                          "JOIN users u ON it.user_id = u.user_id "
                          "WHERE it.product_id = ? "
                          "ORDER BY it.created_at DESC LIMIT ?";
        
        auto pstmt = db->prepareStatement(query);
        if (!pstmt) {
            return;
        }
        
        pstmt->setInt(1, productId);
        pstmt->setInt(2, limit);
        
        std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
        
        if (!res) {
            return;
        }
        
        UI::printHeader("INVENTORY TRANSACTION HISTORY", 80);
        
        int count = 0;
        while (res->next()) {
            count++;
            UI::printSectionHeader("Transaction #" + std::to_string(count), "");
            UI::printCentered("Type: " + std::string(res->getString("transaction_type")), UI::COLOR_BRIGHT_YELLOW);
            UI::printCentered("Quantity Change: " + std::to_string(res->getInt("quantity")), UI::COLOR_BRIGHT_CYAN);
            UI::printCentered("Previous Stock: " + std::to_string(res->getInt("previous_quantity")), UI::COLOR_BRIGHT_WHITE);
            UI::printCentered("New Stock: " + std::to_string(res->getInt("new_quantity")), UI::COLOR_BRIGHT_GREEN);
            UI::printCentered("User: " + std::string(res->getString("username")), UI::COLOR_BRIGHT_WHITE);
            UI::printCentered("Notes: " + std::string(res->getString("notes")), UI::COLOR_WHITE);
            UI::printCentered("Date: " + std::string(res->getString("created_at")), UI::COLOR_BRIGHT_WHITE);
            std::cout << "\n";
        }
        
        if (count == 0) {
            UI::printWarning("No transactions found.");
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Error displaying transaction history" << std::endl;
    }
}

void InventoryManager::displayCategories() {
    try {
        if (!db || !db->isConnected()) {
            UI::printError("Database not connected");
            return;
        }
        
        std::string query = "SELECT category_id, category_name, description, tax_rate "
                          "FROM categories ORDER BY category_id ASC";
        
        auto res = db->executeQuery(query);
        
        if (!res) {
            std::cerr << "Error fetching categories" << std::endl;
            return;
        }
        
        UI::printHeader("AVAILABLE CATEGORIES", 80);
        
        // Calculate padding to center the 80-char table
        const int tableWidth = 80;
        std::string padding = UI::getLeftPadding(tableWidth);
        
        // Table header
        std::cout << padding << UI::COLOR_BRIGHT_CYAN << UI::COLOR_BOLD << std::left 
                  << std::setw(5) << "ID"
                  << std::setw(25) << "Category Name"
                  << std::setw(40) << "Description"
                  << std::setw(10) << "Tax Rate" << UI::COLOR_RESET << std::endl;
        std::cout << padding << UI::COLOR_CYAN << std::string(80, '=') << UI::COLOR_RESET << std::endl;
        
        // Table rows
        int count = 0;
        while (res->next()) {
            count++;
            std::string rowColor = (count % 2 == 0) ? UI::COLOR_BRIGHT_WHITE : UI::COLOR_WHITE;
            std::cout << padding << rowColor << std::left 
                      << std::setw(5) << res->getInt("category_id")
                      << std::setw(25) << res->getString("category_name")
                      << std::setw(40) << res->getString("description")
                      << std::setw(10) << (res->getDouble("tax_rate")) << "%" 
                      << UI::COLOR_RESET << std::endl;
        }
        
        // Table footer
        std::cout << padding << UI::COLOR_CYAN << std::string(80, '=') << UI::COLOR_RESET << std::endl;
        std::cout << padding << UI::COLOR_BRIGHT_YELLOW << "Total: " << count << " categories" << UI::COLOR_RESET << std::endl;
        
        if (count == 0) {
            std::cout << "\n[!] No categories found in database!" << std::endl;
        }
        
    } catch (sql::SQLException& e) {
        std::cerr << "Database error: " << e.what() << std::endl;
    } catch (...) {
        std::cerr << "Error displaying categories" << std::endl;
    }
}

#include "Product.h"
#include "Utils.h"
#include <iostream>
#include <iomanip>

Product::Product() 
    : productId(0), categoryId(0), price(0.0), cost(0.0), 
      stockQuantity(0), reorderLevel(10), isActive(true), taxRate(0.0) {
}

Product::Product(int id, const std::string& bc, const std::string& name, 
                 double pr, int stock)
    : productId(id), barcode(bc), productName(name), price(pr), cost(0.0),
      stockQuantity(stock), categoryId(0), reorderLevel(10), isActive(true), taxRate(0.0) {
}

bool Product::needsReorder() const {
    try {
        return stockQuantity <= reorderLevel && isActive;
    } catch (...) {
        return false;
    }
}

double Product::getProfitMargin() const {
    try {
        if (price <= 0.0) return 0.0;
        return ((price - cost) / price) * 100.0;
    } catch (...) {
        return 0.0;
    }
}

void Product::display() const {
    try {
        UI::printHeader("Product Details", 60);
        std::cout << "Product ID: " << productId << std::endl;
        std::cout << "Barcode: " << barcode << std::endl;
        std::cout << "Name: " << productName << std::endl;
        std::cout << "Category: " << categoryName << std::endl;
        std::cout << "Description: " << description << std::endl;
        std::cout << "Price: $" << std::fixed << std::setprecision(2) << price << std::endl;
        std::cout << "Cost: $" << std::fixed << std::setprecision(2) << cost << std::endl;
        std::cout << "Stock Quantity: " << stockQuantity << std::endl;
        std::cout << "Reorder Level: " << reorderLevel << std::endl;
        std::cout << "Supplier: " << supplier << std::endl;
        std::cout << "Tax Rate: " << std::fixed << std::setprecision(2) << taxRate << "%" << std::endl;
        std::cout << "Profit Margin: " << std::fixed << std::setprecision(2) << getProfitMargin() << "%" << std::endl;
        std::cout << "Status: " << (isActive ? "Active" : "Inactive") << std::endl;
        std::cout << UI::COLOR_BRIGHT_CYAN << std::string(37, '=') << UI::COLOR_RESET << std::endl;
    } catch (...) {
        std::cerr << "Error displaying product details" << std::endl;
    }
}

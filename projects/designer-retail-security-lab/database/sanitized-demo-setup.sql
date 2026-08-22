-- ═══════════════════════════════════════════════════════════════════
-- SANITIZED DATABASE SETUP - PUBLIC PORTFOLIO EDITION
-- Designer Retail Management System - 3 Months Synthetic Test Data
-- All identities and contacts are deliberately non-real. Seeded users are disabled.
-- WARNING: This script drops and recreates designer_retail_db.
-- ═══════════════════════════════════════════════════════════════════

-- Drop existing database
DROP DATABASE IF EXISTS designer_retail_db;

-- Create fresh database
CREATE DATABASE designer_retail_db CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
USE designer_retail_db;

-- ═══════════════════════════════════════════════════════════════════
-- PART 1: CREATE ALL TABLES
-- ═══════════════════════════════════════════════════════════════════

-- Users table
CREATE TABLE users (
    user_id INT AUTO_INCREMENT PRIMARY KEY,
    username VARCHAR(50) UNIQUE NOT NULL,
    password_hash VARCHAR(255) NOT NULL,
    email VARCHAR(100) UNIQUE NOT NULL,
    full_name VARCHAR(100) NOT NULL,
    role ENUM('Superadmin', 'Admin', 'Sales Associate', 'Store Manager') NOT NULL,
    is_active BOOLEAN DEFAULT TRUE,
    failed_login_attempts INT DEFAULT 0,
    account_locked_until TIMESTAMP NULL,
    two_factor_enabled BOOLEAN DEFAULT FALSE,
    two_factor_secret VARCHAR(100),
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    last_login TIMESTAMP NULL,
    INDEX idx_username (username),
    INDEX idx_role (role)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Activity logs table (unified logging including login attempts)
CREATE TABLE activity_logs (
    log_id INT AUTO_INCREMENT PRIMARY KEY,
    user_id INT NULL,                      -- NULL for failed logins (user not found)
    username VARCHAR(50),                  -- Store username for failed login tracking
    activity_type VARCHAR(50) NOT NULL,    -- 'LOGIN_SUCCESS', 'LOGIN_FAILED', 'CREATE_SALE', etc.
    description TEXT,
    ip_address VARCHAR(45),
    success BOOLEAN DEFAULT TRUE,          -- Track success/failure status
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE,
    INDEX idx_user_id (user_id),
    INDEX idx_username (username),
    INDEX idx_activity_type (activity_type),
    INDEX idx_created_at (created_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Categories table
CREATE TABLE categories (
    category_id INT AUTO_INCREMENT PRIMARY KEY,
    category_name VARCHAR(100) NOT NULL UNIQUE,
    description TEXT,
    tax_rate DECIMAL(5,2) DEFAULT 6.00,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_category_name (category_name)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Products table with stock constraint
CREATE TABLE products (
    product_id INT AUTO_INCREMENT PRIMARY KEY,
    barcode VARCHAR(50) UNIQUE NOT NULL,
    product_name VARCHAR(200) NOT NULL,
    description TEXT,
    category_id INT,
    price DECIMAL(10,2) NOT NULL CHECK (price >= 0),
    cost DECIMAL(10,2) NOT NULL CHECK (cost >= 0),
    stock_quantity INT DEFAULT 0 CHECK (stock_quantity >= 0),
    reorder_level INT DEFAULT 10,
    supplier VARCHAR(100),
    is_active BOOLEAN DEFAULT TRUE,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    FOREIGN KEY (category_id) REFERENCES categories(category_id) ON DELETE SET NULL,
    INDEX idx_barcode (barcode),
    INDEX idx_product_name (product_name),
    INDEX idx_stock (stock_quantity)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Inventory transactions table
CREATE TABLE inventory_transactions (
    transaction_id INT AUTO_INCREMENT PRIMARY KEY,
    product_id INT NOT NULL,
    transaction_type ENUM('SALE', 'RESTOCK', 'ADJUSTMENT', 'AUDIT', 'RETURN') NOT NULL,
    quantity INT NOT NULL,
    previous_quantity INT NOT NULL,
    new_quantity INT NOT NULL,
    user_id INT NOT NULL,
    notes TEXT,
    transaction_date TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (product_id) REFERENCES products(product_id) ON DELETE CASCADE,
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE,
    INDEX idx_product_id (product_id),
    INDEX idx_transaction_date (transaction_date)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Customers table
CREATE TABLE customers (
    customer_id INT AUTO_INCREMENT PRIMARY KEY,
    name VARCHAR(100) NOT NULL,
    email VARCHAR(100) UNIQUE NOT NULL,
    phone VARCHAR(20),
    address TEXT,
    customer_segment ENUM('VIP', 'Premium', 'Regular', 'New', 'At-Risk') DEFAULT 'New',
    total_purchases DECIMAL(10,2) DEFAULT 0.00,
    loyalty_points INT DEFAULT 0,
    last_purchase_date DATE,
    remarks TEXT,
    is_active BOOLEAN DEFAULT TRUE,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    INDEX idx_email (email),
    INDEX idx_segment (customer_segment)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Sales table
CREATE TABLE sales (
    sale_id INT AUTO_INCREMENT PRIMARY KEY,
    customer_id INT NULL,
    sale_number VARCHAR(50) UNIQUE NOT NULL,
    user_id INT NOT NULL,
    subtotal DECIMAL(10,2) NOT NULL,
    discount_amount DECIMAL(10,2) DEFAULT 0.00,
    discount_type ENUM('NONE', 'PERCENTAGE', 'FIXED', 'COUPON') DEFAULT 'NONE',
    discount_value VARCHAR(50),
    tax_amount DECIMAL(10,2) DEFAULT 0.00,
    total_amount DECIMAL(10,2) NOT NULL,
    payment_method ENUM('CASH', 'CARD', 'MOBILE', 'BANK_TRANSFER') NOT NULL,
    payment_amount DECIMAL(10,2) NOT NULL,
    change_amount DECIMAL(10,2) DEFAULT 0.00,
    loyalty_points_earned INT DEFAULT 0,
    sale_status ENUM('PENDING', 'COMPLETED', 'REFUNDED', 'CANCELLED') DEFAULT 'COMPLETED',
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    notes TEXT,
    FOREIGN KEY (customer_id) REFERENCES customers(customer_id) ON DELETE SET NULL,
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE,
    INDEX idx_sale_number (sale_number),
    INDEX idx_created_at (created_at),
    INDEX idx_customer_id (customer_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Sale items table
CREATE TABLE sale_items (
    item_id INT AUTO_INCREMENT PRIMARY KEY,
    sale_id INT NOT NULL,
    product_id INT NOT NULL,
    quantity INT NOT NULL,
    unit_price DECIMAL(10,2) NOT NULL,
    discount_amount DECIMAL(10,2) DEFAULT 0.00,
    subtotal DECIMAL(10,2) NOT NULL,
    tax_amount DECIMAL(10,2) DEFAULT 0.00,
    total DECIMAL(10,2) NOT NULL,
    FOREIGN KEY (sale_id) REFERENCES sales(sale_id) ON DELETE CASCADE,
    FOREIGN KEY (product_id) REFERENCES products(product_id) ON DELETE CASCADE,
    INDEX idx_sale_id (sale_id),
    INDEX idx_product_id (product_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Loyalty points table
CREATE TABLE loyalty_points (
    point_id INT AUTO_INCREMENT PRIMARY KEY,
    customer_id INT NOT NULL,
    points INT NOT NULL,
    transaction_type ENUM('EARNED', 'REDEEMED', 'EXPIRED', 'ADJUSTED') NOT NULL,
    sale_id INT,
    notes TEXT,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (customer_id) REFERENCES customers(customer_id) ON DELETE CASCADE,
    FOREIGN KEY (sale_id) REFERENCES sales(sale_id) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- Coupons table
CREATE TABLE coupons (
    coupon_id INT AUTO_INCREMENT PRIMARY KEY,
    coupon_code VARCHAR(50) UNIQUE NOT NULL,
    description TEXT,
    discount_type ENUM('PERCENTAGE', 'FIXED') NOT NULL,
    discount_value DECIMAL(10,2) NOT NULL,
    min_purchase DECIMAL(10,2) DEFAULT 0.00,
    max_discount DECIMAL(10,2),
    valid_from DATE NOT NULL,
    valid_until DATE NOT NULL,
    usage_limit INT,
    times_used INT DEFAULT 0,
    is_active BOOLEAN DEFAULT TRUE,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ═══════════════════════════════════════════════════════════════════
-- PART 2: INSERT TEST DATA (3 Months: Sep, Oct, Nov 2025)
-- ═══════════════════════════════════════════════════════════════════

-- Disabled users preserve foreign-key relationships for synthetic sales records.
-- DISABLED_NO_LOGIN is deliberately not a reusable password hash.
INSERT INTO users (username, password_hash, email, full_name, role, is_active) VALUES
('demo_admin', 'DISABLED_NO_LOGIN', 'demo.admin@example.invalid', 'Demo Administrator', 'Superadmin', FALSE),
('demo_manager', 'DISABLED_NO_LOGIN', 'demo.manager@example.invalid', 'Demo Manager', 'Store Manager', FALSE),
('demo_sales', 'DISABLED_NO_LOGIN', 'demo.sales@example.invalid', 'Demo Sales Associate', 'Sales Associate', FALSE);

-- Insert categories (ID order: 1-4)
INSERT INTO categories (category_name, description, tax_rate) VALUES
('Handbags', 'Designer handbags and purses', 6.00),
('Fragrances', 'Perfumes and colognes', 6.00),
('Accessories', 'Fashion accessories and jewelry', 6.00),
('Ready-to-Wear', 'Designer clothing and apparel', 6.00);

-- Insert products (ID order: 1-15, properly sequenced)
INSERT INTO products (barcode, product_name, description, category_id, price, cost, stock_quantity, reorder_level, supplier) VALUES
-- ID 1-5: Handbags (Category 1)
('DIOR-BAG-001', 'Lady Dior Medium - Black', 'Iconic cannage leather handbag', 1, 5500.00, 2750.00, 15, 5, 'Dior Paris'),
('DIOR-BAG-002', 'Dior Book Tote', 'Embroidered canvas tote bag', 1, 3200.00, 1600.00, 20, 5, 'Dior Paris'),
('DIOR-BAG-003', 'Dior Saddle Bag', 'Curved saddle-shaped bag', 1, 3900.00, 1950.00, 18, 5, 'Dior Paris'),
('DIOR-BAG-004', 'Dior Bobby Bag', 'Compact crossbody bag', 1, 2900.00, 1450.00, 25, 5, 'Dior Paris'),
('DIOR-BAG-005', 'Dior Caro Bag', 'Quilted leather bag', 1, 4200.00, 2100.00, 12, 5, 'Dior Paris'),

-- ID 6-10: Fragrances (Category 2)
('DIOR-PERF-001', 'Miss Dior Eau de Parfum 100ml', 'Floral fragrance for women', 2, 135.00, 65.00, 50, 10, 'Dior Beauty'),
('DIOR-PERF-002', 'J\'adore Eau de Parfum 100ml', 'Iconic womens fragrance', 2, 145.00, 70.00, 55, 10, 'Dior Beauty'),
('DIOR-PERF-003', 'Sauvage Eau de Toilette 100ml', 'Mens fragrance', 2, 120.00, 58.00, 60, 10, 'Dior Beauty'),
('DIOR-PERF-004', 'Dior Homme Intense 100ml', 'Woody mens fragrance', 2, 125.00, 60.00, 45, 10, 'Dior Beauty'),
('DIOR-PERF-005', 'Poison Girl Eau de Toilette 100ml', 'Fruity womens fragrance', 2, 110.00, 53.00, 48, 10, 'Dior Beauty'),

-- ID 11-13: Accessories (Category 3)
('DIOR-ACC-001', 'Dior Oblique Silk Scarf', 'Signature silk scarf', 3, 420.00, 210.00, 30, 10, 'Dior Paris'),
('DIOR-ACC-002', 'Dior Logo Belt', 'Leather belt with CD buckle', 3, 550.00, 275.00, 25, 8, 'Dior Paris'),
('DIOR-ACC-003', 'DiorSignature Sunglasses', 'Designer sunglasses', 3, 485.00, 242.00, 35, 10, 'Dior Paris'),

-- ID 14-15: Ready-to-Wear (Category 4)
('DIOR-RTW-001', 'Dior Silk Dress - Floral', 'Elegant silk dress', 4, 3800.00, 1900.00, 10, 3, 'Dior Paris'),
('DIOR-RTW-002', 'Dior Cashmere Sweater', 'Luxury cashmere sweater', 4, 1500.00, 750.00, 20, 5, 'Dior Paris');

-- Insert customers (ID order: 1-10)
INSERT INTO customers (name, email, phone, customer_segment, total_purchases, loyalty_points, last_purchase_date) VALUES
-- ID 1-2: VIP customers
('Synthetic Customer 01', 'customer001@example.invalid', NULL, 'VIP', 52000.00, 5200, '2025-11-28'),
('Synthetic Customer 02', 'customer002@example.invalid', NULL, 'VIP', 45000.00, 4500, '2025-11-25'),

-- ID 3-4: Premium customers
('Synthetic Customer 03', 'customer003@example.invalid', NULL, 'Premium', 22000.00, 2200, '2025-11-20'),
('Synthetic Customer 04', 'customer004@example.invalid', NULL, 'Premium', 18000.00, 1800, '2025-11-15'),

-- ID 5-6: Regular customers
('Synthetic Customer 05', 'customer005@example.invalid', NULL, 'Regular', 10000.00, 1000, '2025-11-10'),
('Synthetic Customer 06', 'customer006@example.invalid', NULL, 'Regular', 8500.00, 850, '2025-11-05'),

-- ID 7-8: New customers
('Synthetic Customer 07', 'customer007@example.invalid', NULL, 'New', 1500.00, 150, '2025-11-28'),
('Synthetic Customer 08', 'customer008@example.invalid', NULL, 'New', 1200.00, 120, '2025-11-22'),

-- ID 9-10: At-Risk customers
('Synthetic Customer 09', 'customer009@example.invalid', NULL, 'At-Risk', 5000.00, 500, '2025-08-15'),
('Synthetic Customer 10', 'customer010@example.invalid', NULL, 'At-Risk', 4200.00, 420, '2025-07-20');

-- ═══════════════════════════════════════════════════════════════════
-- SALES DATA: 3 MONTHS (September, October, November 2025)
-- Total: 45 sales (15 per month for monthly report testing)
-- ═══════════════════════════════════════════════════════════════════

INSERT INTO sales (sale_id, sale_number, customer_id, user_id, subtotal, tax_amount, total_amount, payment_method, payment_amount, change_amount, loyalty_points_earned, created_at) VALUES
-- ═══════════════════════════════════════════════════════════════════
-- SEPTEMBER 2025 (15 sales) - IDs 1-15
-- ═══════════════════════════════════════════════════════════════════
(1, 'SALE-2025-001', 1, 2, 5500.00, 330.00, 5830.00, 'CARD', 5830.00, 0.00, 583, '2025-09-05 10:30:00'),
(2, 'SALE-2025-002', 2, 2, 3200.00, 192.00, 3392.00, 'CARD', 3392.00, 0.00, 339, '2025-09-07 14:15:00'),
(3, 'SALE-2025-003', 3, 3, 6100.00, 366.00, 6466.00, 'CARD', 6466.00, 0.00, 646, '2025-09-10 11:20:00'),
(4, 'SALE-2025-004', 4, 2, 4200.00, 252.00, 4452.00, 'CARD', 4452.00, 0.00, 445, '2025-09-12 15:45:00'),
(5, 'SALE-2025-005', 5, 3, 2900.00, 174.00, 3074.00, 'CARD', 3074.00, 0.00, 307, '2025-09-15 09:30:00'),
(6, 'SALE-2025-006', 6, 2, 3200.00, 192.00, 3392.00, 'CASH', 3400.00, 8.00, 339, '2025-09-17 13:00:00'),
(7, 'SALE-2025-007', 1, 3, 9700.00, 582.00, 10282.00, 'CARD', 10282.00, 0.00, 1028, '2025-09-19 16:30:00'),
(8, 'SALE-2025-008', 3, 2, 5500.00, 330.00, 5830.00, 'CARD', 5830.00, 0.00, 583, '2025-09-21 10:00:00'),
(9, 'SALE-2025-009', NULL, 2, 420.00, 25.20, 445.20, 'CASH', 450.00, 4.80, 0, '2025-09-22 14:30:00'),
(10, 'SALE-2025-010', 2, 3, 6400.00, 384.00, 6784.00, 'CARD', 6784.00, 0.00, 678, '2025-09-24 11:15:00'),
(11, 'SALE-2025-011', 4, 2, 3900.00, 234.00, 4134.00, 'CARD', 4134.00, 0.00, 413, '2025-09-25 15:20:00'),
(12, 'SALE-2025-012', 5, 3, 4200.00, 252.00, 4452.00, 'CARD', 4452.00, 0.00, 445, '2025-09-26 12:45:00'),
(13, 'SALE-2025-013', NULL, 2, 550.00, 33.00, 583.00, 'CARD', 583.00, 0.00, 0, '2025-09-27 10:30:00'),
(14, 'SALE-2025-014', 6, 3, 1500.00, 90.00, 1590.00, 'CASH', 1600.00, 10.00, 159, '2025-09-28 14:00:00'),
(15, 'SALE-2025-015', NULL, 2, 3800.00, 228.00, 4028.00, 'CARD', 4028.00, 0.00, 0, '2025-09-30 16:45:00'),

-- ═══════════════════════════════════════════════════════════════════
-- OCTOBER 2025 (15 sales) - IDs 16-30
-- ═══════════════════════════════════════════════════════════════════
(16, 'SALE-2025-016', 1, 2, 8900.00, 534.00, 9434.00, 'CARD', 9434.00, 0.00, 943, '2025-10-02 11:00:00'),
(17, 'SALE-2025-017', 3, 3, 3200.00, 192.00, 3392.00, 'CARD', 3392.00, 0.00, 339, '2025-10-05 14:30:00'),
(18, 'SALE-2025-018', 2, 2, 5500.00, 330.00, 5830.00, 'CARD', 5830.00, 0.00, 583, '2025-10-08 10:15:00'),
(19, 'SALE-2025-019', 4, 3, 2900.00, 174.00, 3074.00, 'CARD', 3074.00, 0.00, 307, '2025-10-10 15:45:00'),
(20, 'SALE-2025-020', 5, 2, 3900.00, 234.00, 4134.00, 'CARD', 4134.00, 0.00, 413, '2025-10-12 09:30:00'),
(21, 'SALE-2025-021', NULL, 3, 485.00, 29.10, 514.10, 'CARD', 514.10, 0.00, 0, '2025-10-15 13:20:00'),
(22, 'SALE-2025-022', 6, 2, 4200.00, 252.00, 4452.00, 'CASH', 4500.00, 48.00, 445, '2025-10-17 11:45:00'),
(23, 'SALE-2025-023', 1, 3, 11200.00, 672.00, 11872.00, 'CARD', 11872.00, 0.00, 1187, '2025-10-19 16:00:00'),
(24, 'SALE-2025-024', 3, 2, 4200.00, 252.00, 4452.00, 'CARD', 4452.00, 0.00, 445, '2025-10-22 10:30:00'),
(25, 'SALE-2025-025', NULL, 3, 1350.00, 81.00, 1431.00, 'CASH', 1500.00, 69.00, 0, '2025-10-24 14:15:00'),
(26, 'SALE-2025-026', 2, 2, 3900.00, 234.00, 4134.00, 'CARD', 4134.00, 0.00, 413, '2025-10-25 12:00:00'),
(27, 'SALE-2025-027', 4, 3, 5500.00, 330.00, 5830.00, 'CARD', 5830.00, 0.00, 583, '2025-10-27 15:30:00'),
(28, 'SALE-2025-028', 5, 2, 2900.00, 174.00, 3074.00, 'CARD', 3074.00, 0.00, 307, '2025-10-28 09:45:00'),
(29, 'SALE-2025-029', 6, 3, 3200.00, 192.00, 3392.00, 'CASH', 3400.00, 8.00, 339, '2025-10-30 13:15:00'),
(30, 'SALE-2025-030', NULL, 2, 420.00, 25.20, 445.20, 'CARD', 445.20, 0.00, 0, '2025-10-31 16:45:00'),

-- ═══════════════════════════════════════════════════════════════════
-- NOVEMBER 2025 (15 sales) - IDs 31-45
-- ═══════════════════════════════════════════════════════════════════
(31, 'SALE-2025-031', 1, 2, 7100.00, 426.00, 7526.00, 'CARD', 7526.00, 0.00, 752, '2025-11-01 10:00:00'),
(32, 'SALE-2025-032', 7, 3, 800.00, 48.00, 848.00, 'CASH', 850.00, 2.00, 84, '2025-11-03 14:30:00'),
(33, 'SALE-2025-033', 2, 2, 9800.00, 588.00, 10388.00, 'CARD', 10388.00, 0.00, 1038, '2025-11-05 11:15:00'),
(34, 'SALE-2025-034', 3, 3, 5900.00, 354.00, 6254.00, 'CARD', 6254.00, 0.00, 625, '2025-11-07 15:45:00'),
(35, 'SALE-2025-035', 4, 2, 4200.00, 252.00, 4452.00, 'CARD', 4452.00, 0.00, 445, '2025-11-10 09:30:00'),
(36, 'SALE-2025-036', 5, 3, 3900.00, 234.00, 4134.00, 'CARD', 4134.00, 0.00, 413, '2025-11-12 13:00:00'),
(37, 'SALE-2025-037', NULL, 2, 550.00, 33.00, 583.00, 'CARD', 583.00, 0.00, 0, '2025-11-15 10:45:00'),
(38, 'SALE-2025-038', 6, 3, 2900.00, 174.00, 3074.00, 'CASH', 3100.00, 26.00, 307, '2025-11-17 14:20:00'),
(39, 'SALE-2025-039', 1, 2, 10600.00, 636.00, 11236.00, 'CARD', 11236.00, 0.00, 1123, '2025-11-20 16:00:00'),
(40, 'SALE-2025-040', 8, 3, 1200.00, 72.00, 1272.00, 'CARD', 1272.00, 0.00, 127, '2025-11-22 11:30:00'),
(41, 'SALE-2025-041', 2, 2, 3200.00, 192.00, 3392.00, 'CARD', 3392.00, 0.00, 339, '2025-11-23 15:15:00'),
(42, 'SALE-2025-042', 3, 3, 4200.00, 252.00, 4452.00, 'CARD', 4452.00, 0.00, 445, '2025-11-25 10:00:00'),
(43, 'SALE-2025-043', NULL, 2, 3200.00, 192.00, 3392.00, 'CARD', 3392.00, 0.00, 0, '2025-11-27 13:45:00'),
(44, 'SALE-2025-044', 4, 3, 5500.00, 330.00, 5830.00, 'CARD', 5830.00, 0.00, 583, '2025-11-28 16:30:00'),
(45, 'SALE-2025-045', 7, 2, 700.00, 42.00, 742.00, 'CASH', 750.00, 8.00, 74, '2025-11-30 12:00:00');

-- ═══════════════════════════════════════════════════════════════════
-- SALE ITEMS - Products sold in each transaction
-- ═══════════════════════════════════════════════════════════════════
INSERT INTO sale_items (sale_id, product_id, quantity, unit_price, subtotal, tax_amount, total) VALUES
-- September Sales (IDs 1-15)
(1, 1, 1, 5500.00, 5500.00, 330.00, 5830.00),
(2, 2, 1, 3200.00, 3200.00, 192.00, 3392.00),
(3, 1, 1, 5500.00, 5500.00, 330.00, 5830.00), (3, 6, 4, 135.00, 540.00, 32.40, 572.40),
(4, 5, 1, 4200.00, 4200.00, 252.00, 4452.00),
(5, 4, 1, 2900.00, 2900.00, 174.00, 3074.00),
(6, 2, 1, 3200.00, 3200.00, 192.00, 3392.00),
(7, 1, 1, 5500.00, 5500.00, 330.00, 5830.00), (7, 5, 1, 4200.00, 4200.00, 252.00, 4452.00),
(8, 1, 1, 5500.00, 5500.00, 330.00, 5830.00),
(9, 11, 1, 420.00, 420.00, 25.20, 445.20),
(10, 2, 2, 3200.00, 6400.00, 384.00, 6784.00),
(11, 3, 1, 3900.00, 3900.00, 234.00, 4134.00),
(12, 5, 1, 4200.00, 4200.00, 252.00, 4452.00),
(13, 12, 1, 550.00, 550.00, 33.00, 583.00),
(14, 15, 1, 1500.00, 1500.00, 90.00, 1590.00),
(15, 14, 1, 3800.00, 3800.00, 228.00, 4028.00),

-- October Sales (IDs 16-30)
(16, 3, 1, 3900.00, 3900.00, 234.00, 4134.00), (16, 1, 1, 5500.00, 5000.00, 300.00, 5300.00),
(17, 2, 1, 3200.00, 3200.00, 192.00, 3392.00),
(18, 1, 1, 5500.00, 5500.00, 330.00, 5830.00),
(19, 4, 1, 2900.00, 2900.00, 174.00, 3074.00),
(20, 3, 1, 3900.00, 3900.00, 234.00, 4134.00),
(21, 13, 1, 485.00, 485.00, 29.10, 514.10),
(22, 5, 1, 4200.00, 4200.00, 252.00, 4452.00),
(23, 1, 2, 5500.00, 11000.00, 660.00, 11660.00),
(24, 5, 1, 4200.00, 4200.00, 252.00, 4452.00),
(25, 6, 10, 135.00, 1350.00, 81.00, 1431.00),
(26, 3, 1, 3900.00, 3900.00, 234.00, 4134.00),
(27, 1, 1, 5500.00, 5500.00, 330.00, 5830.00),
(28, 4, 1, 2900.00, 2900.00, 174.00, 3074.00),
(29, 2, 1, 3200.00, 3200.00, 192.00, 3392.00),
(30, 11, 1, 420.00, 420.00, 25.20, 445.20),

-- November Sales (IDs 31-45)
(31, 2, 1, 3200.00, 3200.00, 192.00, 3392.00), (31, 3, 1, 3900.00, 3900.00, 234.00, 4134.00),
(32, 8, 5, 120.00, 600.00, 36.00, 636.00), (32, 11, 1, 420.00, 200.00, 12.00, 212.00),
(33, 1, 1, 5500.00, 5500.00, 330.00, 5830.00), (33, 5, 1, 4200.00, 4200.00, 252.00, 4452.00),
(34, 1, 1, 5500.00, 5500.00, 330.00, 5830.00), (34, 11, 1, 420.00, 400.00, 24.00, 424.00),
(35, 5, 1, 4200.00, 4200.00, 252.00, 4452.00),
(36, 3, 1, 3900.00, 3900.00, 234.00, 4134.00),
(37, 12, 1, 550.00, 550.00, 33.00, 583.00),
(38, 4, 1, 2900.00, 2900.00, 174.00, 3074.00),
(39, 3, 2, 3900.00, 7800.00, 468.00, 8268.00), (39, 4, 1, 2900.00, 2800.00, 168.00, 2968.00),
(40, 6, 3, 135.00, 405.00, 24.30, 429.30), (40, 8, 2, 120.00, 240.00, 14.40, 254.40), (40, 11, 1, 420.00, 420.00, 25.20, 445.20),
(41, 2, 1, 3200.00, 3200.00, 192.00, 3392.00),
(42, 5, 1, 4200.00, 4200.00, 252.00, 4452.00),
(43, 2, 1, 3200.00, 3200.00, 192.00, 3392.00),
(44, 1, 1, 5500.00, 5500.00, 330.00, 5830.00),
(45, 7, 4, 145.00, 580.00, 34.80, 614.80), (45, 8, 1, 120.00, 120.00, 7.20, 127.20);

-- ═══════════════════════════════════════════════════════════════════
-- PART 3: CREATE VIEWS FOR REPORTS
-- ═══════════════════════════════════════════════════════════════════

-- Low stock products view
CREATE OR REPLACE VIEW low_stock_products AS
SELECT 
    p.product_id,
    p.barcode,
    p.product_name,
    c.category_name,
    p.price,
    p.stock_quantity,
    p.reorder_level,
    (p.reorder_level - p.stock_quantity) as units_needed,
    (p.price * p.stock_quantity) as current_value,
    p.supplier
FROM products p
LEFT JOIN categories c ON p.category_id = c.category_id
WHERE p.stock_quantity <= p.reorder_level 
  AND p.is_active = TRUE
ORDER BY p.product_id ASC;

-- Product performance view
CREATE OR REPLACE VIEW product_performance AS
SELECT 
    p.product_id,
    p.barcode,
    p.product_name,
    c.category_name,
    COUNT(DISTINCT s.sale_id) as times_sold,
    COALESCE(SUM(si.quantity), 0) as total_units_sold,
    COALESCE(SUM(si.total), 0.00) as total_revenue,
    COALESCE(AVG(si.unit_price), 0.00) as avg_sale_price,
    p.stock_quantity as current_stock
FROM products p
LEFT JOIN categories c ON p.category_id = c.category_id
LEFT JOIN sale_items si ON p.product_id = si.product_id
LEFT JOIN sales s ON si.sale_id = s.sale_id AND s.sale_status = 'COMPLETED'
WHERE p.is_active = TRUE
GROUP BY p.product_id, p.barcode, p.product_name, c.category_name, p.stock_quantity
ORDER BY p.product_id ASC;

-- Employee performance view
CREATE OR REPLACE VIEW employee_performance AS
SELECT 
    u.user_id,
    u.username,
    u.full_name,
    u.role,
    COUNT(DISTINCT s.sale_id) as total_sales,
    COALESCE(SUM(s.total_amount), 0.00) as total_revenue,
    COALESCE(AVG(s.total_amount), 0.00) as avg_sale_value,
    COALESCE(SUM(s.discount_amount), 0.00) as total_discounts_given
FROM users u
LEFT JOIN sales s ON u.user_id = s.user_id AND s.sale_status = 'COMPLETED'
WHERE u.is_active = TRUE
GROUP BY u.user_id, u.username, u.full_name, u.role
ORDER BY u.user_id ASC;

-- ═══════════════════════════════════════════════════════════════════
-- VERIFICATION AND SUCCESS MESSAGE
-- ═══════════════════════════════════════════════════════════════════

SELECT '[OK] DATABASE SETUP COMPLETE - 3 MONTHS TEST DATA!' as status;
SELECT '' as blank1;
SELECT '=== DATABASE SUMMARY ===' as summary;
SELECT CONCAT('Tables: 10 (optimized schema)') as tables;
SELECT CONCAT('Products: ', COUNT(*), ' items (ID 1-15 in sequence)') as products FROM products;
SELECT CONCAT('Customers: ', COUNT(*), ' (ID 1-10 in sequence)') as customers FROM customers;
SELECT CONCAT('Sales Period: September - November 2025') as period;
SELECT CONCAT('Total Sales: ', COUNT(*), ' transactions (15 per month)') as sales FROM sales;
SELECT CONCAT('September Revenue: $', FORMAT(SUM(total_amount), 2)) as sep_rev FROM sales WHERE MONTH(created_at) = 9;
SELECT CONCAT('October Revenue: $', FORMAT(SUM(total_amount), 2)) as oct_rev FROM sales WHERE MONTH(created_at) = 10;
SELECT CONCAT('November Revenue: $', FORMAT(SUM(total_amount), 2)) as nov_rev FROM sales WHERE MONTH(created_at) = 11;
SELECT CONCAT('Total Revenue: $', FORMAT(SUM(total_amount), 2)) as total_revenue FROM sales;
SELECT '' as blank2;
SELECT '=== READY FOR SCHEMA AND REPORT REVIEW ===' as ready;
SELECT 'Demo accounts are disabled; provision local credentials before application login.' as account_status;
SELECT 'All IDs in proper sequence (1, 2, 3...)' as id_order;
SELECT 'Monthly reports ready for testing!' as reports;
SELECT 'Colorful UI enabled!' as ui_status;

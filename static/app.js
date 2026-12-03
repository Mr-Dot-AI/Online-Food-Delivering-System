(() => {
  const MAX_ORDER_ITEMS = 20;

  const state = {
    menu: [],
    categories: [],
    selectedCategory: "All",
    search: "",
    sort: "default",
    cart: loadSavedCart(), // [{ foodId, name, price, quantity }]
    pendingCustomer: null,
    adminToken: sessionStorage.getItem("ns_admin_token") || "",
    adminName: sessionStorage.getItem("ns_admin_name") || "",
  };

  const els = {
    toast: document.getElementById("toast"),
    navBtns: document.querySelectorAll(".nav-btn"),
    tabPanels: document.querySelectorAll(".tab-panel"),
    searchInput: document.getElementById("search-input"),
    sortSelect: document.getElementById("sort-select"),
    categoryBar: document.getElementById("category-bar"),
    menuGrid: document.getElementById("menu-grid"),
    menuCount: document.getElementById("menu-count"),
    cartBadge: document.getElementById("cart-badge"),
    clearCartBtn: document.getElementById("clear-cart-btn"),
    cartEmpty: document.getElementById("cart-empty"),
    cartList: document.getElementById("cart-list"),
    billBox: document.getElementById("bill-box"),
    billSubtotal: document.getElementById("bill-subtotal"),
    billDiscount: document.getElementById("bill-discount"),
    billTotal: document.getElementById("bill-total"),
    discountHint: document.getElementById("discount-hint"),
    checkoutForm: document.getElementById("checkout-form"),
    custName: document.getElementById("cust-name"),
    custPhone: document.getElementById("cust-phone"),
    custAddress: document.getElementById("cust-address"),
    custEmail: document.getElementById("cust-email"),
    checkoutError: document.getElementById("checkout-error"),
    receiptCard: document.getElementById("receipt-card"),
    reviewModal: document.getElementById("review-modal"),
    reviewModalBody: document.getElementById("review-modal-body"),
    closeModalBtn: document.getElementById("close-modal-btn"),
    editOrderBtn: document.getElementById("edit-order-btn"),
    confirmOrderBtn: document.getElementById("confirm-order-btn"),
    trackForm: document.getElementById("track-form"),
    trackId: document.getElementById("track-id"),
    trackPhone: document.getElementById("track-phone"),
    trackResult: document.getElementById("track-result"),
    historyForm: document.getElementById("history-form"),
    historyPhone: document.getElementById("history-phone"),
    historyResult: document.getElementById("history-result"),
    adminLoginBox: document.getElementById("admin-login-box"),
    adminLoginForm: document.getElementById("admin-login-form"),
    adminUser: document.getElementById("admin-user"),
    adminPass: document.getElementById("admin-pass"),
    adminLoginError: document.getElementById("admin-login-error"),
    adminDashboard: document.getElementById("admin-dashboard"),
    adminNameLabel: document.getElementById("admin-name-label"),
    adminRefreshBtn: document.getElementById("admin-refresh-btn"),
    adminLogoutBtn: document.getElementById("admin-logout-btn"),
    adminSortBtn: document.getElementById("admin-sort-btn"),
    salesReportBox: document.getElementById("sales-report-box"),
    addFoodForm: document.getElementById("add-food-form"),
    newFoodName: document.getElementById("new-food-name"),
    newFoodCat: document.getElementById("new-food-cat"),
    newFoodPrice: document.getElementById("new-food-price"),
    adminMenuTbody: document.getElementById("admin-menu-tbody"),
    adminOrdersTbody: document.getElementById("admin-orders-tbody"),
    adminCustomersTbody: document.getElementById("admin-customers-tbody"),
  };

  function loadSavedCart() {
    try {
      const raw = localStorage.getItem("ns_cart");
      const parsed = raw ? JSON.parse(raw) : [];
      return Array.isArray(parsed) ? parsed : [];
    } catch {
      return [];
    }
  }

  function saveCart() {
    try {
      localStorage.setItem("ns_cart", JSON.stringify(state.cart));
    } catch {
      // Ignore storage quota errors.
    }
  }

  function fmtPrice(val) {
    return `Rs. ${Number(val).toFixed(2)}`;
  }

  function escapeHtml(text) {
    const div = document.createElement("div");
    div.textContent = String(text ?? "");
    return div.innerHTML;
  }

  let toastTimer = null;
  function showToast(message, isError = false) {
    els.toast.textContent = message;
    els.toast.classList.toggle("error", isError);
    els.toast.classList.remove("hidden");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => {
      els.toast.classList.add("hidden");
    }, 3500);
  }

  async function api(url, options = {}) {
    const headers = { ...(options.headers || {}) };
    if (options.body && !headers["Content-Type"]) {
      headers["Content-Type"] = "application/json";
    }
    if (state.adminToken) {
      headers.Authorization = `Bearer ${state.adminToken}`;
    }
    const res = await fetch(url, { ...options, headers });
    const data = await res.json().catch(() => ({}));
    if (!res.ok) {
      const err = new Error(data.error || `Request failed (${res.status})`);
      err.status = res.status;
      throw err;
    }
    return data;
  }

  function switchTab(tabName) {
    els.navBtns.forEach((btn) => {
      btn.classList.toggle("active", btn.dataset.tab === tabName);
    });
    els.tabPanels.forEach((panel) => {
      panel.classList.toggle("active", panel.id === `tab-${tabName}`);
    });
    if (tabName === "order") {
      fetchMenu();
    } else if (tabName === "admin" && state.adminToken) {
      loadAdminOverview();
    }
  }

  async function fetchMenu() {
    const params = new URLSearchParams();
    if (state.search.trim()) params.set("q", state.search.trim());
    if (state.selectedCategory && state.selectedCategory !== "All") {
      params.set("category", state.selectedCategory);
    }
    if (state.sort !== "default") {
      params.set("sort", state.sort);
    }
    try {
      const data = await api(`/api/menu?${params.toString()}`);
      state.menu = data.items || [];
      state.categories = ["All", ...(data.categories || [])];
      syncCartWithLiveMenu();
      renderCategories();
      renderMenu();
      renderCart();
    } catch (err) {
      showToast(err.message, true);
    }
  }

  function syncCartWithLiveMenu() {
    // Only filter when showing unfiltered menu so search/category filtering doesn't drop cart items.
    if (state.search.trim() || state.selectedCategory !== "All") return;
    const liveMap = new Map(state.menu.map((item) => [item.id, item]));
    state.cart = state.cart
      .filter((entry) => liveMap.has(entry.foodId))
      .map((entry) => {
        const live = liveMap.get(entry.foodId);
        return {
          foodId: live.id,
          name: live.name,
          price: live.price,
          quantity: entry.quantity,
        };
      });
    saveCart();
  }

  function renderCategories() {
    els.categoryBar.innerHTML = "";
    state.categories.forEach((cat) => {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = `cat-pill${state.selectedCategory === cat ? " active" : ""}`;
      btn.textContent = cat;
      btn.addEventListener("click", () => {
        state.selectedCategory = cat;
        fetchMenu();
      });
      els.categoryBar.appendChild(btn);
    });
  }

  function getCartQty(foodId) {
    const found = state.cart.find((item) => item.foodId === foodId);
    return found ? found.quantity : 0;
  }

  function addToCart(food) {
    const existing = state.cart.find((item) => item.foodId === food.id);
    if (existing) {
      existing.quantity += 1;
    } else {
      if (state.cart.length >= MAX_ORDER_ITEMS) {
        showToast(`Maximum ${MAX_ORDER_ITEMS} distinct items allowed per order.`, true);
        return;
      }
      state.cart.push({
        foodId: food.id,
        name: food.name,
        price: food.price,
        quantity: 1,
      });
    }
    saveCart();
    renderMenu();
    renderCart();
  }

  function updateCartQty(foodId, delta) {
    const idx = state.cart.findIndex((item) => item.foodId === foodId);
    if (idx === -1) return;
    state.cart[idx].quantity += delta;
    if (state.cart[idx].quantity <= 0) {
      state.cart.splice(idx, 1);
    }
    saveCart();
    renderMenu();
    renderCart();
  }

  function removeFromCart(foodId) {
    state.cart = state.cart.filter((item) => item.foodId !== foodId);
    saveCart();
    renderMenu();
    renderCart();
  }

  function computeBill() {
    const subtotal = state.cart.reduce((sum, it) => sum + it.price * it.quantity, 0);
    const discount = subtotal >= 500 ? subtotal * 0.05 : 0;
    const total = subtotal - discount;
    return {
      subtotal: Number(subtotal.toFixed(2)),
      discount: Number(discount.toFixed(2)),
      extraCharge: 0,
      total: Number(total.toFixed(2)),
    };
  }

  function renderMenu() {
    els.menuCount.textContent = `${state.menu.length} item${state.menu.length === 1 ? "" : "s"} available`;
    if (!state.menu.length) {
      els.menuGrid.innerHTML = `<div class="card empty-state">No matching food items found.</div>`;
      return;
    }

    els.menuGrid.innerHTML = "";
    state.menu.forEach((food) => {
      const qty = getCartQty(food.id);
      const card = document.createElement("article");
      card.className = "food-card";
      card.innerHTML = `
        <img class="food-img" src="${escapeHtml(food.image)}" alt="${escapeHtml(food.name)}" loading="lazy">
        <div class="food-body">
          <div class="food-meta">
            <span>${escapeHtml(food.category)}</span>
            <span>#${food.id}</span>
          </div>
          <h3 class="food-title">${escapeHtml(food.name)}</h3>
          <p class="food-desc">${escapeHtml(food.description)}</p>
          <div class="food-footer">
            <span class="price">${fmtPrice(food.price)}</span>
            <div class="food-action"></div>
          </div>
        </div>
      `;

      const actionWrap = card.querySelector(".food-action");
      if (qty > 0) {
        const stepper = document.createElement("div");
        stepper.className = "stepper";
        stepper.innerHTML = `
          <button type="button" aria-label="Decrease quantity">&minus;</button>
          <span>${qty}</span>
          <button type="button" aria-label="Increase quantity">+</button>
        `;
        const [decBtn, incBtn] = stepper.querySelectorAll("button");
        decBtn.addEventListener("click", () => updateCartQty(food.id, -1));
        incBtn.addEventListener("click", () => updateCartQty(food.id, 1));
        actionWrap.appendChild(stepper);
      } else {
        const addBtn = document.createElement("button");
        addBtn.type = "button";
        addBtn.className = "btn btn-primary btn-sm";
        addBtn.textContent = "Add to Cart";
        addBtn.addEventListener("click", () => addToCart(food));
        actionWrap.appendChild(addBtn);
      }

      els.menuGrid.appendChild(card);
    });
  }

  function renderCart() {
    const totalCount = state.cart.reduce((sum, it) => sum + it.quantity, 0);
    els.cartBadge.textContent = String(totalCount);

    const hasItems = state.cart.length > 0;
    els.cartEmpty.classList.toggle("hidden", hasItems);
    els.clearCartBtn.classList.toggle("hidden", !hasItems);
    els.billBox.classList.toggle("hidden", !hasItems);
    els.checkoutForm.classList.toggle("hidden", !hasItems);

    els.cartList.innerHTML = "";
    if (!hasItems) return;

    state.cart.forEach((item) => {
      const li = document.createElement("li");
      li.className = "cart-item";
      li.innerHTML = `
        <div class="cart-item-info">
          <div class="cart-item-name">${escapeHtml(item.name)}</div>
          <div class="cart-item-sub">${fmtPrice(item.price)} &times; ${item.quantity} = <strong>${fmtPrice(item.price * item.quantity)}</strong></div>
        </div>
        <div class="cart-item-controls">
          <div class="stepper">
            <button type="button" aria-label="Decrease quantity">&minus;</button>
            <span>${item.quantity}</span>
            <button type="button" aria-label="Increase quantity">+</button>
          </div>
          <button type="button" class="link-btn" aria-label="Remove item">Remove</button>
        </div>
      `;
      const [decBtn, incBtn] = li.querySelectorAll(".stepper button");
      decBtn.addEventListener("click", () => updateCartQty(item.foodId, -1));
      incBtn.addEventListener("click", () => updateCartQty(item.foodId, 1));
      li.querySelector(".link-btn").addEventListener("click", () => removeFromCart(item.foodId));
      els.cartList.appendChild(li);
    });

    const bill = computeBill();
    els.billSubtotal.textContent = fmtPrice(bill.subtotal);
    els.billDiscount.textContent = `- ${fmtPrice(bill.discount)}`;
    els.billTotal.textContent = fmtPrice(bill.total);
    if (bill.subtotal >= 500) {
      els.discountHint.textContent = "5% discount applied on your order.";
    } else {
      const remaining = (500 - bill.subtotal).toFixed(2);
      els.discountHint.textContent = `Add Rs. ${remaining} more to get a 5% discount.`;
    }
  }

  function openReviewModal(customer) {
    state.pendingCustomer = customer;
    const bill = computeBill();
    const rowsHtml = state.cart
      .map(
        (it) => `
          <tr>
            <td>${escapeHtml(it.name)}</td>
            <td>${it.quantity}</td>
            <td>${fmtPrice(it.price)}</td>
            <td>${fmtPrice(it.price * it.quantity)}</td>
          </tr>
        `
      )
      .join("");

    els.reviewModalBody.innerHTML = `
      <div class="receipt-box">
        <div><strong>Customer:</strong> ${escapeHtml(customer.name)}</div>
        <div><strong>Phone:</strong> ${escapeHtml(customer.phone)}</div>
        <div><strong>Address:</strong> ${escapeHtml(customer.address)}</div>
        ${customer.email ? `<div><strong>Email:</strong> ${escapeHtml(customer.email)}</div>` : ""}
      </div>
      <table class="receipt-items">
        <thead>
          <tr><th>Item</th><th>Qty</th><th>Price</th><th>Amount</th></tr>
        </thead>
        <tbody>${rowsHtml}</tbody>
      </table>
      <div class="bill-box">
        <div class="bill-row"><span>Subtotal</span><span>${fmtPrice(bill.subtotal)}</span></div>
        <div class="bill-row"><span>Discount</span><span>- ${fmtPrice(bill.discount)}</span></div>
        <div class="bill-row"><span>Additional Charge</span><span>Rs. 0.00</span></div>
        <div class="bill-row bill-total"><span>Total Payable</span><span>${fmtPrice(bill.total)}</span></div>
      </div>
    `;
    els.reviewModal.classList.remove("hidden");
  }

  function closeReviewModal() {
    els.reviewModal.classList.add("hidden");
  }

  function renderReceiptHtml(order, { allowCancel = false } = {}) {
    const itemsRows = (order.items || [])
      .map(
        (it) => `
          <tr>
            <td>${escapeHtml(it.foodName)}</td>
            <td>${it.quantity}</td>
            <td>${fmtPrice(it.price)}</td>
            <td>${fmtPrice(it.price * it.quantity)}</td>
          </tr>
        `
      )
      .join("");

    const canCancel = allowCancel && order.status === "Pending";

    return `
      <div class="receipt-box" data-order-id="${order.id}">
        <div class="receipt-header">
          <div>
            <strong>Order #${order.id}</strong>
            <div class="muted-text">Date: ${escapeHtml(order.date)}</div>
          </div>
          <span class="status-pill status-${escapeHtml(order.status)}">${escapeHtml(order.status)}</span>
        </div>
        ${order.customerName ? `<div><strong>Customer:</strong> ${escapeHtml(order.customerName)}</div>` : ""}
        <div><strong>Phone:</strong> ${escapeHtml(order.customerPhone)}</div>
        ${order.customerAddress ? `<div><strong>Address:</strong> ${escapeHtml(order.customerAddress)}</div>` : ""}
        <table class="receipt-items">
          <thead>
            <tr><th>Food</th><th>Qty</th><th>Price</th><th>Amount</th></tr>
          </thead>
          <tbody>${itemsRows}</tbody>
        </table>
        <div class="bill-row"><span>Subtotal</span><span>${fmtPrice(order.subtotal)}</span></div>
        <div class="bill-row"><span>Discount</span><span>- ${fmtPrice(order.discount)}</span></div>
        <div class="bill-row"><span>Additional Charge</span><span>${fmtPrice(order.extraCharge)}</span></div>
        <div class="bill-row bill-total"><span>Total</span><span>${fmtPrice(order.total)}</span></div>
        ${
          canCancel
            ? `<div style="margin-top:10px;"><button type="button" class="btn btn-danger btn-sm cancel-order-btn" data-id="${order.id}" data-phone="${escapeHtml(order.customerPhone)}">Cancel Pending Order</button></div>`
            : ""
        }
      </div>
    `;
  }

  async function submitOrder() {
    if (!state.pendingCustomer) return;
    els.confirmOrderBtn.disabled = true;
    els.confirmOrderBtn.textContent = "Placing Order...";
    try {
      const payload = {
        ...state.pendingCustomer,
        items: state.cart.map((it) => ({ foodId: it.foodId, quantity: it.quantity })),
      };
      const data = await api("/api/orders", {
        method: "POST",
        body: JSON.stringify(payload),
      });
      closeReviewModal();
      state.cart = [];
      saveCart();
      renderMenu();
      renderCart();

      const order = data.order;
      els.receiptCard.innerHTML = `
        <div class="card-header">
          <h2>Order Placed!</h2>
          <button type="button" id="hide-receipt-btn" class="link-btn">Dismiss</button>
        </div>
        <p class="muted-text">Please note your Order ID <strong>#${order.id}</strong> for tracking.</p>
        ${renderReceiptHtml(order, { allowCancel: true })}
      `;
      els.receiptCard.classList.remove("hidden");
      els.receiptCard.querySelector("#hide-receipt-btn").addEventListener("click", () => {
        els.receiptCard.classList.add("hidden");
      });
      attachCancelHandlers(els.receiptCard, () => {
        els.receiptCard.querySelector(".status-pill").textContent = "Cancelled";
        els.receiptCard.querySelector(".status-pill").className = "status-pill status-Cancelled";
      });
      showToast(`Order #${order.id} placed successfully!`);
    } catch (err) {
      showToast(err.message, true);
    } finally {
      els.confirmOrderBtn.disabled = false;
      els.confirmOrderBtn.textContent = "Confirm & Place Order";
    }
  }

  function attachCancelHandlers(container, onSuccess) {
    container.querySelectorAll(".cancel-order-btn").forEach((btn) => {
      btn.addEventListener("click", async () => {
        const orderId = btn.dataset.id;
        const phone = btn.dataset.phone;
        try {
          const data = await api(`/api/orders/${orderId}/cancel`, {
            method: "POST",
            body: JSON.stringify({ phone }),
          });
          showToast(`Order #${orderId} cancelled.`);
          onSuccess(data.order);
        } catch (err) {
          showToast(err.message, true);
        }
      });
    });
  }

  async function loadAdminOverview() {
    try {
      const data = await api("/api/admin/overview");
      els.adminLoginBox.classList.add("hidden");
      els.adminDashboard.classList.remove("hidden");
      els.adminNameLabel.textContent = data.admin;
      renderSalesReport(data.salesReport);
      renderAdminMenu(data.foods || []);
      renderAdminOrders(data.orders || []);
      renderAdminCustomers(data.customers || []);
    } catch (err) {
      if (err.status === 401) {
        clearAdminSession();
      } else {
        showToast(err.message, true);
      }
    }
  }

  function clearAdminSession() {
    state.adminToken = "";
    state.adminName = "";
    sessionStorage.removeItem("ns_admin_token");
    sessionStorage.removeItem("ns_admin_name");
    els.adminDashboard.classList.add("hidden");
    els.adminLoginBox.classList.remove("hidden");
  }

  function renderSalesReport(report) {
    els.salesReportBox.innerHTML = `
      <div class="stat-card">
        <div class="stat-label">Report Date</div>
        <div class="stat-value">${escapeHtml(report.date)}</div>
      </div>
      <div class="stat-card">
        <div class="stat-label">Orders Today (Excl. Cancelled)</div>
        <div class="stat-value">${report.totalOrders}</div>
      </div>
      <div class="stat-card">
        <div class="stat-label">Daily Revenue</div>
        <div class="stat-value">${fmtPrice(report.revenue)}</div>
      </div>
    `;
  }

  function renderAdminMenu(foods) {
    els.adminMenuTbody.innerHTML = "";
    foods.forEach((food) => {
      const tr = document.createElement("tr");
      tr.innerHTML = `
        <td>${food.id}</td>
        <td>${escapeHtml(food.name)}</td>
        <td>${escapeHtml(food.category)}</td>
        <td>
          <input type="number" class="input price-inline" min="0" step="0.01" value="${food.price.toFixed(2)}">
          <button type="button" class="btn btn-secondary btn-sm save-price-btn">Save</button>
        </td>
        <td>
          <button type="button" class="btn btn-sm ${food.available ? "btn-secondary" : "btn-primary"} toggle-avail-btn">
            ${food.available ? "Available" : "Unavailable"}
          </button>
        </td>
        <td>
          <button type="button" class="btn btn-danger btn-sm remove-food-btn">Remove</button>
        </td>
      `;

      const priceInput = tr.querySelector(".price-inline");
      tr.querySelector(".save-price-btn").addEventListener("click", async () => {
        try {
          await api(`/api/admin/menu/${food.id}`, {
            method: "PATCH",
            body: JSON.stringify({ price: Number(priceInput.value) }),
          });
          showToast(`Updated price for ${food.name}.`);
          loadAdminOverview();
        } catch (err) {
          showToast(err.message, true);
        }
      });

      tr.querySelector(".toggle-avail-btn").addEventListener("click", async () => {
        try {
          await api(`/api/admin/menu/${food.id}`, {
            method: "PATCH",
            body: JSON.stringify({ available: !food.available }),
          });
          showToast(`Updated availability for ${food.name}.`);
          loadAdminOverview();
        } catch (err) {
          showToast(err.message, true);
        }
      });

      tr.querySelector(".remove-food-btn").addEventListener("click", async () => {
        try {
          await api(`/api/admin/menu/${food.id}`, { method: "DELETE" });
          showToast(`Removed ${food.name}.`);
          loadAdminOverview();
        } catch (err) {
          showToast(err.message, true);
        }
      });

      els.adminMenuTbody.appendChild(tr);
    });
  }

  function renderAdminOrders(orders) {
    els.adminOrdersTbody.innerHTML = "";
    if (!orders.length) {
      els.adminOrdersTbody.innerHTML = `<tr><td colspan="6" class="muted-text">No orders found.</td></tr>`;
      return;
    }
    const statuses = ["Pending", "Processing", "Completed", "Cancelled"];
    orders.forEach((order) => {
      const itemsText = (order.items || [])
        .map((it) => `${it.foodName} x${it.quantity}`)
        .join(", ");
      const optionsHtml = statuses
        .map(
          (st) =>
            `<option value="${st}"${order.status === st ? " selected" : ""}>${st}</option>`
        )
        .join("");

      const tr = document.createElement("tr");
      tr.innerHTML = `
        <td>#${order.id}</td>
        <td>${escapeHtml(order.date)}</td>
        <td>
          <div>${escapeHtml(order.customerName || "Customer")}</div>
          <div class="muted-text">${escapeHtml(order.customerPhone)}</div>
        </td>
        <td>${escapeHtml(itemsText)}</td>
        <td>${fmtPrice(order.total)}</td>
        <td>
          <select class="input status-select">${optionsHtml}</select>
        </td>
      `;
      tr.querySelector(".status-select").addEventListener("change", async (e) => {
        try {
          await api(`/api/admin/orders/${order.id}/status`, {
            method: "PATCH",
            body: JSON.stringify({ status: e.target.value }),
          });
          showToast(`Order #${order.id} status set to ${e.target.value}.`);
          loadAdminOverview();
        } catch (err) {
          showToast(err.message, true);
        }
      });
      els.adminOrdersTbody.appendChild(tr);
    });
  }

  function renderAdminCustomers(customers) {
    els.adminCustomersTbody.innerHTML = "";
    if (!customers.length) {
      els.adminCustomersTbody.innerHTML = `<tr><td colspan="5" class="muted-text">No customer records found.</td></tr>`;
      return;
    }
    customers.forEach((c) => {
      const tr = document.createElement("tr");
      tr.innerHTML = `
        <td>${c.id}</td>
        <td>${escapeHtml(c.name)}</td>
        <td>${escapeHtml(c.phone)}</td>
        <td>${escapeHtml(c.address)}</td>
        <td>${escapeHtml(c.email || "-")}</td>
      `;
      els.adminCustomersTbody.appendChild(tr);
    });
  }

  // Event wiring
  els.navBtns.forEach((btn) => {
    btn.addEventListener("click", () => switchTab(btn.dataset.tab));
  });

  let searchTimer = null;
  els.searchInput.addEventListener("input", () => {
    state.search = els.searchInput.value;
    clearTimeout(searchTimer);
    searchTimer = setTimeout(fetchMenu, 180);
  });

  els.sortSelect.addEventListener("change", () => {
    state.sort = els.sortSelect.value;
    fetchMenu();
  });

  els.clearCartBtn.addEventListener("click", () => {
    state.cart = [];
    saveCart();
    renderMenu();
    renderCart();
  });

  els.checkoutForm.addEventListener("submit", (e) => {
    e.preventDefault();
    els.checkoutError.classList.add("hidden");
    const name = els.custName.value.trim();
    const phone = els.custPhone.value.trim();
    const address = els.custAddress.value.trim();
    const email = els.custEmail.value.trim();

    if (!name || !phone || !address) {
      els.checkoutError.textContent = "Please enter your full name, phone number, and complete address.";
      els.checkoutError.classList.remove("hidden");
      return;
    }
    if (!state.cart.length) {
      els.checkoutError.textContent = "Your cart is empty.";
      els.checkoutError.classList.remove("hidden");
      return;
    }
    openReviewModal({ name, phone, address, email });
  });

  els.closeModalBtn.addEventListener("click", closeReviewModal);
  els.editOrderBtn.addEventListener("click", closeReviewModal);
  els.confirmOrderBtn.addEventListener("click", submitOrder);

  els.trackForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    const id = els.trackId.value.trim();
    const phone = els.trackPhone.value.trim();
    try {
      const data = await api(
        `/api/orders/track?id=${encodeURIComponent(id)}&phone=${encodeURIComponent(phone)}`
      );
      els.trackResult.innerHTML = renderReceiptHtml(data.order, { allowCancel: true });
      attachCancelHandlers(els.trackResult, (updated) => {
        els.trackResult.innerHTML = renderReceiptHtml(updated, { allowCancel: false });
      });
    } catch (err) {
      els.trackResult.innerHTML = `<p class="error-text">${escapeHtml(err.message)}</p>`;
    }
  });

  els.historyForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    const phone = els.historyPhone.value.trim();
    try {
      const data = await api(`/api/orders/history?phone=${encodeURIComponent(phone)}`);
      const orders = data.orders || [];
      if (!orders.length) {
        els.historyResult.innerHTML = `<p class="muted-text">No order history found for this phone number.</p>`;
        return;
      }
      const reloadHistory = () => els.historyForm.dispatchEvent(new Event("submit"));
      els.historyResult.innerHTML = orders
        .map((o) => renderReceiptHtml(o, { allowCancel: true }))
        .join("");
      attachCancelHandlers(els.historyResult, reloadHistory);
    } catch (err) {
      els.historyResult.innerHTML = `<p class="error-text">${escapeHtml(err.message)}</p>`;
    }
  });

  els.adminLoginForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    els.adminLoginError.classList.add("hidden");
    try {
      const data = await api("/api/admin/login", {
        method: "POST",
        body: JSON.stringify({
          username: els.adminUser.value.trim(),
          password: els.adminPass.value,
        }),
      });
      state.adminToken = data.token;
      state.adminName = data.admin;
      sessionStorage.setItem("ns_admin_token", data.token);
      sessionStorage.setItem("ns_admin_name", data.admin);
      els.adminPass.value = "";
      loadAdminOverview();
    } catch (err) {
      els.adminLoginError.textContent = err.message;
      els.adminLoginError.classList.remove("hidden");
    }
  });

  els.adminRefreshBtn.addEventListener("click", loadAdminOverview);
  els.adminLogoutBtn.addEventListener("click", async () => {
    try {
      await api("/api/admin/logout", { method: "POST", body: "{}" });
    } catch {
      // Ignore logout errors.
    }
    clearAdminSession();
  });

  els.adminSortBtn.addEventListener("click", async () => {
    try {
      await api("/api/admin/menu/sort", { method: "POST", body: "{}" });
      showToast("Menu sorted by price (low to high).");
      loadAdminOverview();
    } catch (err) {
      showToast(err.message, true);
    }
  });

  els.addFoodForm.addEventListener("submit", async (e) => {
    e.preventDefault();
    try {
      await api("/api/admin/menu", {
        method: "POST",
        body: JSON.stringify({
          name: els.newFoodName.value.trim(),
          category: els.newFoodCat.value.trim(),
          price: Number(els.newFoodPrice.value),
        }),
      });
      els.newFoodName.value = "";
      els.newFoodCat.value = "";
      els.newFoodPrice.value = "";
      showToast("Food item added.");
      loadAdminOverview();
    } catch (err) {
      showToast(err.message, true);
    }
  });

  // Initial boot
  fetchMenu();
})();

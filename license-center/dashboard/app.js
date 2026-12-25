// ASHKAR LICENSE CENTER Admin Dashboard Client
// Security: Session token stored strictly in JS memory (never localStorage/sessionStorage).
// XSS Safety: All dynamic text uses textContent; zero innerHTML injection.

let sessionToken = null;
let cachedProducts = [];
let lastGenerated = null;

const $ = (id) => document.getElementById(id);

function getApiBase() {
  const val = $('api-base').value.trim().replace(/\/+$/, '');
  return val;
}

async function apiFetch(path, options = {}) {
  const headers = { 'Content-Type': 'application/json', ...(options.headers || {}) };
  if (sessionToken) headers.Authorization = `Bearer ${sessionToken}`;
  const res = await fetch(`${getApiBase()}${path}`, { ...options, headers });
  const data = await res.json().catch(() => ({}));
  if (!res.ok) {
    throw new Error(data.message || `Request failed (${res.status})`);
  }
  return data;
}

function showToast(msg, isError = false) {
  const el = $('global-toast');
  el.textContent = msg;
  el.style.borderColor = isError ? '#c85c4b' : '#568e86';
  el.style.background = isError ? '#fbe4df' : '#e6f3f0';
  el.classList.remove('hidden');
  setTimeout(() => el.classList.add('hidden'), 4500);
}

function showAuthMsg(msg, isError = false) {
  const el = $('auth-message');
  el.textContent = msg;
  el.style.borderColor = isError ? '#c85c4b' : '#568e86';
  el.classList.remove('hidden');
}

function clearEl(el) {
  while (el.firstChild) el.removeChild(el.firstChild);
}

function tdText(text) {
  const td = document.createElement('td');
  td.textContent = text ?? '';
  return td;
}

function pillNode(text, kind) {
  const span = document.createElement('span');
  span.className = `pill pill-${kind}`;
  span.textContent = text;
  return span;
}

function btnNode(label, cls, onClick) {
  const b = document.createElement('button');
  b.type = 'button';
  b.className = `btn ${cls}`;
  b.textContent = label;
  b.addEventListener('click', onClick);
  return b;
}

async function checkAdminStatus() {
  try {
    const status = await apiFetch('/api/v1/admin/status');
    if (status.initialized) {
      $('auth-title').textContent = 'Administrator Sign In';
      $('bootstrap-form').classList.add('hidden');
      $('login-form').classList.remove('hidden');
    } else {
      $('auth-title').textContent = 'First-Run Administrator Setup';
      $('auth-subtitle').textContent = 'Create the initial owner account for ASHKAR LICENSE CENTER.';
      $('login-form').classList.add('hidden');
      $('bootstrap-form').classList.remove('hidden');
    }
  } catch (err) {
    $('login-form').classList.remove('hidden');
    showAuthMsg(`API connection check: ${err.message}. Verify API Base URL if hosted separately.`, true);
  }
}

$('api-base').addEventListener('change', checkAdminStatus);

$('bootstrap-form').addEventListener('submit', async (e) => {
  e.preventDefault();
  try {
    const res = await apiFetch('/api/v1/admin/bootstrap', {
      method: 'POST',
      body: JSON.stringify({
        username: $('boot-user').value.trim(),
        email: $('boot-email').value.trim(),
        password: $('boot-pass').value,
        bootstrapSecret: $('boot-secret').value,
        enableTotp: $('boot-totp').checked,
      }),
    });
    let msg = 'Administrator created! Sign in now.';
    if (res.totpSecret) {
      msg += ` Save your TOTP secret: ${res.totpSecret}`;
    }
    showAuthMsg(msg, false);
    await checkAdminStatus();
  } catch (err) {
    showAuthMsg(err.message, true);
  }
});

$('login-form').addEventListener('submit', async (e) => {
  e.preventDefault();
  try {
    const res = await apiFetch('/api/v1/admin/login', {
      method: 'POST',
      body: JSON.stringify({
        identifier: $('login-id').value.trim(),
        password: $('login-pass').value,
        totpCode: $('login-totp').value.trim() || undefined,
      }),
    });
    sessionToken = res.token;
    $('admin-badge').textContent = `${res.admin.username} (${res.admin.email})`;
    $('auth-view').classList.add('hidden');
    $('dashboard-view').classList.remove('hidden');
    $('header-actions').classList.remove('hidden');
    await loadAllInitial();
  } catch (err) {
    showAuthMsg(err.message, true);
  }
});

$('btn-logout').addEventListener('click', async () => {
  try {
    await apiFetch('/api/v1/admin/logout', { method: 'POST' });
  } catch {
    // ignore
  }
  sessionToken = null;
  $('dashboard-view').classList.add('hidden');
  $('header-actions').classList.add('hidden');
  $('auth-view').classList.remove('hidden');
  $('login-pass').value = '';
  $('login-totp').value = '';
});

document.querySelectorAll('.tab').forEach((tab) => {
  tab.addEventListener('click', async () => {
    document.querySelectorAll('.tab').forEach((t) => t.classList.remove('active'));
    document.querySelectorAll('.tab-panel').forEach((p) => p.classList.add('hidden'));
    tab.classList.add('active');
    const name = tab.dataset.tab;
    $(`tab-${name}`).classList.remove('hidden');
    if (name === 'overview') await loadOverview();
    if (name === 'products' || name === 'manual-sale') await loadProducts();
    if (name === 'customers') await loadCustomers();
    if (name === 'licenses') await loadLicenses();
    if (name === 'transfers') await loadTransfers();
    if (name === 'security') await loadAuditLogs();
  });
});

async function loadAllInitial() {
  await Promise.all([loadOverview(), loadProducts()]);
}

async function loadOverview() {
  try {
    const data = await apiFetch('/api/v1/admin/overview');
    const s = data.stats;
    const grid = $('kpi-grid');
    clearEl(grid);
    const items = [
      ['Total Products', s.totalProducts],
      ['Total Customers', s.totalCustomers],
      ['Total Licenses', s.totalLicenses],
      ['Activated', s.activatedLicenses],
      ['Unused', s.unusedLicenses],
      ['Revoked', s.revokedLicenses],
      ['Pending Transfers', s.pendingTransferRequests],
    ];
    for (const [lbl, val] of items) {
      const box = document.createElement('div');
      box.className = 'kpi-box';
      const l = document.createElement('div');
      l.className = 'lbl';
      l.textContent = lbl;
      const v = document.createElement('div');
      v.className = 'val';
      v.textContent = String(val ?? 0);
      box.append(l, v);
      grid.appendChild(box);
    }

    const tbody = $('product-sales-table').querySelector('tbody');
    clearEl(tbody);
    for (const row of data.productSales || []) {
      const tr = document.createElement('tr');
      tr.append(
        tdText(row.product_number),
        tdText(`${row.name} (${row.product_id})`),
        tdText(row.version),
        (() => {
          const td = document.createElement('td');
          td.appendChild(pillNode(row.status, row.status === 'active' ? 'green' : 'amber'));
          return td;
        })(),
        tdText(String(row.total_licenses || 0)),
        tdText(String(row.activated_count || 0))
      );
      tbody.appendChild(tr);
    }

    const limits = $('free-tier-list');
    clearEl(limits);
    const f = data.freeTierLimits;
    const rows = [
      `Cloudflare Workers: ${f.workersRequestsPerDay.toLocaleString()} requests/day (${f.workersCpuMsPerRequest} ms CPU/req)`,
      `Cloudflare D1 Reads: ${f.d1ReadsPerDay.toLocaleString()} rows/day`,
      `Cloudflare D1 Writes: ${f.d1WritesPerDay.toLocaleString()} rows/day`,
      `Cloudflare D1 Storage: ${f.d1StorageGb} GB account total`,
      `Cloudflare Pages: Unlimited static bandwidth & 500 builds/month`,
    ];
    for (const txt of rows) {
      const li = document.createElement('li');
      li.textContent = txt;
      limits.appendChild(li);
    }
  } catch (err) {
    showToast(err.message, true);
  }
}

async function loadProducts() {
  try {
    const data = await apiFetch('/api/v1/admin/products');
    cachedProducts = data.products || [];

    const sel = $('ml-product');
    clearEl(sel);
    for (const p of cachedProducts) {
      const opt = document.createElement('option');
      opt.value = p.product_id;
      opt.textContent = `#${p.product_number} — ${p.name} (${p.version})`;
      if (p.product_id === 'ASHKAR_SUB_GLUE') opt.selected = true;
      sel.appendChild(opt);
    }

    const tbody = $('products-table').querySelector('tbody');
    clearEl(tbody);
    for (const p of cachedProducts) {
      const tr = document.createElement('tr');
      const actionsTd = document.createElement('td');
      actionsTd.className = 'btn-row';
      actionsTd.appendChild(
        btnNode(p.status === 'active' ? 'Disable' : 'Enable', 'btn-secondary', async () => {
          await apiFetch(`/api/v1/admin/products/${encodeURIComponent(p.product_id)}`, {
            method: 'PATCH',
            body: JSON.stringify({ status: p.status === 'active' ? 'disabled' : 'active' }),
          });
          showToast(`Product ${p.product_id} updated.`);
          await loadProducts();
        })
      );
      actionsTd.appendChild(
        btnNode('Edit Ver/URL', 'btn-teal', async () => {
          const nextVer = window.prompt('Product Version:', p.version);
          if (nextVer === null) return;
          const nextUrl = window.prompt('Download URL:', p.download_url || '');
          if (nextUrl === null) return;
          await apiFetch(`/api/v1/admin/products/${encodeURIComponent(p.product_id)}`, {
            method: 'PATCH',
            body: JSON.stringify({ version: nextVer.trim(), downloadUrl: nextUrl.trim() }),
          });
          showToast(`Updated ${p.name}`);
          await loadProducts();
        })
      );

      const stTd = document.createElement('td');
      stTd.appendChild(pillNode(p.status, p.status === 'active' ? 'green' : 'amber'));
      tr.append(
        tdText(p.product_number),
        tdText(p.product_id),
        tdText(p.name),
        tdText(p.version),
        tdText(String(p.activation_limit)),
        stTd,
        actionsTd
      );
      tbody.appendChild(tr);
    }
  } catch (err) {
    showToast(err.message, true);
  }
}

$('manual-license-form').addEventListener('submit', async (e) => {
  e.preventDefault();
  try {
    const res = await apiFetch('/api/v1/admin/licenses', {
      method: 'POST',
      body: JSON.stringify({
        productId: $('ml-product').value,
        customerEmail: $('ml-email').value.trim(),
        customerName: $('ml-name').value.trim(),
        orderReference: $('ml-order').value.trim() || undefined,
        licenseType: $('ml-type').value,
        maxDevices: Number($('ml-devices').value) || 1,
      }),
    });
    lastGenerated = res;
    $('gen-prod').textContent = `${res.productName} (${res.productId})`;
    $('gen-email').textContent = res.customerEmail;
    $('gen-key-text').textContent = res.licenseKey;
    $('generated-key-box').classList.remove('hidden');
    showToast('License generated! Copy it now before leaving.');
  } catch (err) {
    showToast(err.message, true);
  }
});

$('btn-copy-key').addEventListener('click', async () => {
  if (!lastGenerated) return;
  await navigator.clipboard.writeText(lastGenerated.licenseKey);
  showToast('License key copied to clipboard.');
});

$('btn-copy-delivery').addEventListener('click', async () => {
  if (!lastGenerated) return;
  const text =
    `Thank you for purchasing ${lastGenerated.productName}!\n` +
    `Registered Email: ${lastGenerated.customerEmail}\n` +
    `License Key: ${lastGenerated.licenseKey}\n` +
    `Order Reference: ${lastGenerated.orderReference}\n\n` +
    `Activation Steps:\n1. Install the VST3 plugin.\n2. Open it in your DAW.\n3. Enter your Registered Email and License Key above to activate this computer.`;
  await navigator.clipboard.writeText(text);
  showToast('Customer delivery message copied.');
});

$('add-product-form').addEventListener('submit', async (e) => {
  e.preventDefault();
  try {
    await apiFetch('/api/v1/admin/products', {
      method: 'POST',
      body: JSON.stringify({
        productNumber: $('p-num').value.trim(),
        productId: $('p-id').value.trim().toUpperCase(),
        name: $('p-name').value.trim(),
        productType: $('p-type').value,
        version: $('p-ver').value.trim(),
        downloadUrl: $('p-url').value.trim(),
        activationLimit: Number($('p-limit').value) || 1,
        licenseType: $('p-ltype').value,
        requiresHardwareActivation: $('p-hwid').checked,
      }),
    });
    e.target.reset();
    showToast('New product registered in ASHKAR LICENSE CENTER.');
    await loadProducts();
  } catch (err) {
    showToast(err.message, true);
  }
});

async function loadCustomers() {
  try {
    const q = $('cust-search').value.trim();
    const data = await apiFetch(`/api/v1/admin/customers?q=${encodeURIComponent(q)}`);
    const tbody = $('customers-table').querySelector('tbody');
    clearEl(tbody);
    for (const c of data.customers || []) {
      const tr = document.createElement('tr');
      const tdAct = document.createElement('td');
      tdAct.appendChild(
        btnNode('View History', 'btn-secondary', async () => {
          const detail = await apiFetch(`/api/v1/admin/customers/${c.id}`);
          $('cust-detail-title').textContent = `${detail.customer.email_normalized} — History`;
          const body = $('cust-detail-body');
          clearEl(body);
          const summary = document.createElement('p');
          summary.textContent = `Licenses: ${detail.licenses.length} | Orders: ${detail.orders.length}`;
          body.appendChild(summary);
          for (const l of detail.licenses) {
            const p = document.createElement('p');
            p.className = 'small';
            p.textContent = `${l.product_id} · ${l.key_prefix}-...-${l.key_last4} · ${l.status} (${l.activation_status}) · Order ${l.order_reference}`;
            body.appendChild(p);
          }
          $('customer-detail-card').classList.remove('hidden');
        })
      );
      tr.append(
        tdText(String(c.id)),
        tdText(c.email_normalized),
        tdText(c.name || '-'),
        tdText(String(c.license_count || 0)),
        tdText(String(c.order_count || 0)),
        tdText((c.created_at || '').slice(0, 10)),
        tdAct
      );
      tbody.appendChild(tr);
    }
  } catch (err) {
    showToast(err.message, true);
  }
}

async function loadLicenses() {
  try {
    const q = $('lic-search').value.trim();
    const data = await apiFetch(`/api/v1/admin/licenses?q=${encodeURIComponent(q)}`);
    const tbody = $('licenses-table').querySelector('tbody');
    clearEl(tbody);
    for (const l of data.licenses || []) {
      const tr = document.createElement('tr');
      const stTd = document.createElement('td');
      stTd.appendChild(pillNode(l.status, l.status === 'active' ? 'green' : 'red'));
      const actTd = document.createElement('td');
      actTd.appendChild(pillNode(l.activation_status, l.activation_status === 'activated' ? 'green' : 'amber'));

      const opsTd = document.createElement('td');
      opsTd.className = 'btn-row';
      if (l.status === 'active') {
        opsTd.appendChild(
          btnNode('Revoke', 'btn-danger', async () => {
            await apiFetch(`/api/v1/admin/licenses/${encodeURIComponent(l.id)}/revoke`, { method: 'POST', body: '{}' });
            showToast('License revoked.');
            await loadLicenses();
          })
        );
      } else {
        opsTd.appendChild(
          btnNode('Restore', 'btn-teal', async () => {
            await apiFetch(`/api/v1/admin/licenses/${encodeURIComponent(l.id)}/restore`, { method: 'POST', body: '{}' });
            showToast('License restored.');
            await loadLicenses();
          })
        );
      }
      if (l.authorized_device_fingerprint) {
        opsTd.appendChild(
          btnNode('Reset Device', 'btn-secondary', async () => {
            await apiFetch(`/api/v1/admin/licenses/${encodeURIComponent(l.id)}/reset-device`, { method: 'POST', body: '{}' });
            showToast('Device authorization cleared.');
            await loadLicenses();
          })
        );
      }
      opsTd.appendChild(
        btnNode('History', 'btn-secondary', async () => {
          const hist = await apiFetch(`/api/v1/admin/licenses/${encodeURIComponent(l.id)}/activations`);
          $('lic-history-title').textContent = `Activation History (${l.key_prefix}-...-${l.key_last4})`;
          const body = $('lic-history-body');
          clearEl(body);
          if (!hist.activations.length) {
            const p = document.createElement('p');
            p.textContent = 'No activation records yet.';
            body.appendChild(p);
          } else {
            for (const a of hist.activations) {
              const p = document.createElement('p');
              p.className = 'small';
              p.textContent = `${a.status.toUpperCase()} · Device ${String(a.device_fingerprint).slice(0, 16)}... · v${a.plugin_version} · Activated ${a.activated_at}`;
              body.appendChild(p);
            }
          }
          $('lic-history-card').classList.remove('hidden');
        })
      );

      tr.append(
        tdText(`${l.key_prefix}-****-${l.key_last4}`),
        tdText(l.product_id),
        tdText(l.customer_email),
        tdText(l.order_reference || '-'),
        stTd,
        actTd,
        tdText(l.authorized_device_fingerprint ? `${l.authorized_device_fingerprint.slice(0, 14)}...` : 'Unbound'),
        opsTd
      );
      tbody.appendChild(tr);
    }
  } catch (err) {
    showToast(err.message, true);
  }
}

async function loadTransfers() {
  try {
    const data = await apiFetch('/api/v1/admin/transfers');
    const tbody = $('transfers-table').querySelector('tbody');
    clearEl(tbody);
    for (const t of data.transfers || []) {
      const tr = document.createElement('tr');
      const stTd = document.createElement('td');
      stTd.appendChild(pillNode(t.status, t.status === 'approved' ? 'green' : t.status === 'rejected' ? 'red' : 'amber'));
      const actTd = document.createElement('td');
      actTd.className = 'btn-row';
      if (t.status === 'pending') {
        actTd.appendChild(
          btnNode('Approve', 'btn-teal', async () => {
            await apiFetch(`/api/v1/admin/transfers/${t.id}/approve`, { method: 'POST', body: '{}' });
            showToast('Transfer approved; old device cleared.');
            await loadTransfers();
          })
        );
        actTd.appendChild(
          btnNode('Reject', 'btn-danger', async () => {
            await apiFetch(`/api/v1/admin/transfers/${t.id}/reject`, { method: 'POST', body: '{}' });
            showToast('Transfer rejected.');
            await loadTransfers();
          })
        );
      } else {
        actTd.textContent = t.reviewed_by || '-';
      }

      tr.append(
        tdText(String(t.id)),
        tdText(t.customer_email),
        tdText(t.product_id),
        tdText(t.old_device_fingerprint ? `${t.old_device_fingerprint.slice(0, 12)}...` : 'None'),
        tdText(`${String(t.new_device_fingerprint).slice(0, 12)}...`),
        tdText(t.reason || '-'),
        stTd,
        actTd
      );
      tbody.appendChild(tr);
    }
  } catch (err) {
    showToast(err.message, true);
  }
}

async function loadAuditLogs() {
  try {
    const data = await apiFetch('/api/v1/admin/audit-logs');
    const tbody = $('audit-table').querySelector('tbody');
    clearEl(tbody);
    for (const log of data.logs || []) {
      const tr = document.createElement('tr');
      tr.append(
        tdText(log.created_at),
        tdText(`${log.actor_type}:${log.actor_id}`),
        tdText(log.action),
        tdText(`${log.target_type}:${log.target_id}`),
        tdText(log.details_json)
      );
      tbody.appendChild(tr);
    }
  } catch (err) {
    showToast(err.message, true);
  }
}

$('btn-refresh-overview').addEventListener('click', loadOverview);
$('btn-refresh-products').addEventListener('click', loadProducts);
$('btn-cust-search').addEventListener('click', loadCustomers);
$('btn-lic-search').addEventListener('click', loadLicenses);
$('btn-refresh-transfers').addEventListener('click', loadTransfers);
$('btn-refresh-audit').addEventListener('click', loadAuditLogs);
$('btn-close-cust-detail').addEventListener('click', () => $('customer-detail-card').classList.add('hidden'));
$('btn-close-lic-history').addEventListener('click', () => $('lic-history-card').classList.add('hidden'));

$('btn-setup-totp').addEventListener('click', async () => {
  try {
    const res = await apiFetch('/api/v1/admin/totp/setup', { method: 'POST', body: '{}' });
    $('totp-secret-val').textContent = res.secret;
    $('totp-uri-val').textContent = res.otpauthUri;
    $('totp-setup-box').classList.remove('hidden');
  } catch (err) {
    showToast(err.message, true);
  }
});

$('btn-enable-totp').addEventListener('click', async () => {
  try {
    await apiFetch('/api/v1/admin/totp/enable', {
      method: 'POST',
      body: JSON.stringify({ code: $('totp-verify-code').value.trim() }),
    });
    $('totp-setup-box').classList.add('hidden');
    showToast('TOTP 2FA is now enabled on your administrator account.');
  } catch (err) {
    showToast(err.message, true);
  }
});

$('btn-export-backup').addEventListener('click', async () => {
  try {
    const backup = await apiFetch('/api/v1/admin/backup/export');
    const blob = new Blob([JSON.stringify(backup, null, 2)], { type: 'application/json' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = `ashkar-license-center-backup-${new Date().toISOString().slice(0, 10)}.json`;
    a.click();
    URL.revokeObjectURL(url);
    showToast('Database backup exported.');
  } catch (err) {
    showToast(err.message, true);
  }
});

$('btn-prune-logs').addEventListener('click', async () => {
  try {
    const res = await apiFetch('/api/v1/admin/audit-logs/prune', {
      method: 'POST',
      body: JSON.stringify({ retainDays: 90 }),
    });
    showToast(`Pruned ${res.deleted} old audit log rows.`);
    await loadAuditLogs();
  } catch (err) {
    showToast(err.message, true);
  }
});

checkAdminStatus();

/**
 * ASHKAR Website Checkout -> ASHKAR LICENSE CENTER Integration Sample (Node.js 20+)
 *
 * Usage:
 *   Run this ONLY on your website's server/serverless backend AFTER verifying
 *   the payment gateway webhook or server-side payment signature (Card / UPI / etc.).
 *   NEVER call /api/v1/orders/fulfill from browser JavaScript and NEVER expose
 *   WEBSITE_FULFILL_SECRET in client code.
 */

import { createHmac } from 'node:crypto';

const LICENSE_CENTER_URL =
  process.env.ASHKAR_LICENSE_CENTER_URL || 'https://ashkar-license-center.YOUR_SUBDOMAIN.workers.dev';
const WEBSITE_FULFILL_SECRET = process.env.WEBSITE_FULFILL_SECRET || '';

/**
 * Verifies a payment gateway HMAC signature (example helper; adapt to your Card/UPI provider's exact webhook spec)
 */
export function verifyPaymentWebhookSignature(rawWebhookBody, receivedSignatureHex, webhookSecret) {
  const expected = createHmac('sha256', webhookSecret).update(rawWebhookBody).digest('hex');
  return expected.length === receivedSignatureHex.length && expected === receivedSignatureHex.toLowerCase();
}

/**
 * Calls POST /api/v1/orders/fulfill with Bearer authentication + HMAC-SHA256 timestamped body signature.
 */
export async function fulfillVerifiedOrder({
  orderId,
  customerEmail,
  customerName = '',
  productId = 'ASHKAR_SUB_GLUE',
  paymentReference,
  amountMinor,
  currency = 'INR',
  purchasedAt = new Date().toISOString(),
}) {
  if (!WEBSITE_FULFILL_SECRET) {
    throw new Error('WEBSITE_FULFILL_SECRET is missing on the website server.');
  }

  const payload = {
    orderId,
    customerEmail,
    customerName,
    productId,
    paymentReference,
    amountMinor,
    currency,
    purchasedAt,
  };

  const rawBody = JSON.stringify(payload);
  const timestamp = String(Math.floor(Date.now() / 1000));
  const signature = createHmac('sha256', WEBSITE_FULFILL_SECRET)
    .update(`${timestamp}.${rawBody}`)
    .digest('hex');

  const response = await fetch(`${LICENSE_CENTER_URL}/api/v1/orders/fulfill`, {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json',
      Authorization: `Bearer ${WEBSITE_FULFILL_SECRET}`,
      'X-Ashkar-Timestamp': timestamp,
      'X-Ashkar-Signature': signature,
    },
    body: rawBody,
  });

  const data = await response.json();
  if (!response.ok || !data.ok) {
    throw new Error(`Fulfillment failed (${response.status}): ${data.message || data.code}`);
  }

  // Zero-cost delivery: store licenseKey & downloadUrl in your website's order record
  // and display them directly on the customer's Order Confirmation / Downloads page.
  return {
    orderId: data.orderId,
    licenseId: data.licenseId,
    licenseKey: data.licenseKey, // Present on initial creation (duplicate calls return maskedLicenseKey)
    maskedLicenseKey: data.maskedLicenseKey,
    productName: data.productName,
    productVersion: data.productVersion,
    downloadUrl: data.downloadUrl,
    activationInstructions: data.activationInstructions,
  };
}

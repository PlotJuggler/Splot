#!/usr/bin/env node
/**
 * Take a screenshot of a WASM example using Puppeteer
 * Usage: node scripts/screenshot.js [url] [output.png]
 */

const puppeteer = require('puppeteer');

async function takeScreenshot(url, outputPath) {
  const browser = await puppeteer.launch(
      { headless: true, args: ['--no-sandbox', '--disable-setuid-sandbox'] });

  const page = await browser.newPage();
  await page.setViewport({ width: 1280, height: 720 });

  // Collect console messages
  const consoleLogs = [];
  page.on('console', msg => {
    consoleLogs.push(`[${msg.type()}] ${msg.text()}`);
  });

  // Collect errors
  const errors = [];
  page.on('pageerror', err => {
    errors.push(err.toString());
  });

  try {
    // Navigate and wait for network to be idle
    await page.goto(url, { waitUntil: 'networkidle0', timeout: 10000 });

    // Wait a bit for WebGL to render
    await new Promise(r => setTimeout(r, 1000));

    // Take screenshot
    await page.screenshot({ path: outputPath });
    console.log(`Screenshot saved to: ${outputPath}`);

    // Print console logs
    if (consoleLogs.length > 0) {
      console.log('\n--- Browser Console ---');
      consoleLogs.forEach(log => console.log(log));
    }

    // Print errors
    if (errors.length > 0) {
      console.log('\n--- Errors ---');
      errors.forEach(err => console.error(err));
    }

  } catch (err) {
    console.error('Error:', err.message);
  }

  await browser.close();
}

const url = process.argv[2] || 'http://localhost:8080/02_triangle.html';
const output = process.argv[3] || '/tmp/wasm_screenshot.png';

takeScreenshot(url, output);

import { expect, test } from '@playwright/test';
test.beforeEach(async ({ page }) => {
  await page.goto('/');
  await expect(page.getByRole('dialog', { name: 'Agent Studio', exact: true })).toBeVisible();
});
test('boots both apps without errors or horizontal overflow', async ({ page }) => {
  const errors: string[] = [];
  page.on('pageerror', (error) => errors.push(error.message));
  await expect(page.getByRole('dialog')).toHaveCount(2);
  await expect(page.getByRole('button', { name: 'Start', exact: true })).toBeVisible();
  expect(await page.evaluate(() => document.documentElement.scrollWidth <= window.innerWidth)).toBe(
    true,
  );
  expect(errors).toEqual([]);
});
test('streams a local answer and keeps conversations separate', async ({ page }) => {
  const app = page.getByRole('dialog', { name: 'Agent Studio', exact: true });
  await app.getByRole('button', { name: 'How’s MRR?', exact: true }).click();
  await expect(app.getByRole('log')).toContainText('$84,230');
  await expect(app.getByRole('button', { name: 'How’s MRR?', exact: true })).toBeEnabled();
  if (await app.getByLabel('Choose agent').isVisible())
    await app.getByLabel('Choose agent').selectOption('sql');
  else await app.getByRole('button', { name: 'SQL Queries the warehouse' }).click();
  await expect(app.getByRole('log')).not.toContainText('$84,230');
  await app.getByRole('textbox', { name: 'Message SQL' }).fill('Write a query');
  await app.getByRole('button', { name: 'Send', exact: true }).click();
  await expect(app.getByRole('log')).toContainText('SELECT');
});
test('search launches apps and terminal never executes a shell', async ({ page }) => {
  await page.getByRole('button', { name: 'Start', exact: true }).click();
  await page.getByRole('textbox', { name: 'Search apps' }).fill('Terminal');
  await page.getByRole('textbox', { name: 'Search apps' }).press('Enter');
  const app = page.getByRole('dialog', { name: 'Terminal', exact: true });
  await app.getByRole('textbox').fill('echo <script>alert(1)</script>');
  await app.getByRole('textbox').press('Enter');
  await expect(app).toContainText('command not found: echo');
  await app.getByRole('textbox').fill('accent Infinity');
  await app.getByRole('textbox').press('Enter');
  await expect(app).toContainText('usage: accent <0-360>');
  await app.getByRole('textbox').fill('open revenue');
  await app.getByRole('textbox').press('Enter');
  await expect(page.getByRole('dialog', { name: 'Revenue', exact: true })).toBeVisible();
});
test('quick settings, calendar and visual lock work', async ({ page }) => {
  await page.getByRole('button', { name: 'Quick settings', exact: true }).click();
  const panel = page.getByRole('region', { name: 'Quick settings panel', exact: true });
  await panel.getByRole('button', { name: 'Dark mode', exact: true }).click();
  await expect(page.locator('.dos')).toHaveAttribute('data-dark', '0');
  await panel.getByRole('slider', { name: 'Brightness' }).fill('50');
  await page.getByRole('button', { name: 'Notifications and calendar', exact: true }).click();
  await expect(page.getByText('No new notifications', { exact: true })).toBeVisible();
  await page.getByRole('button', { name: 'Start', exact: true }).click();
  await page.getByRole('button', { name: 'Lock', exact: true }).click();
  await expect(page.getByRole('button', { name: 'Unlock', exact: true })).toBeVisible();
  await expect(page.getByRole('button', { name: 'Start', exact: true })).toHaveCount(0);
  await page.getByRole('button', { name: 'Unlock', exact: true }).click();
  await expect(page.getByRole('button', { name: 'Unlock', exact: true })).toHaveCount(0);
});
test('minimize restores from taskbar and close removes a window', async ({ page }) => {
  const app = page.getByRole('dialog', { name: 'Agent Studio', exact: true });
  await app.getByRole('button', { name: 'Minimize', exact: true }).click();
  await expect(app).toBeHidden();
  await page
    .getByRole('navigation', { name: 'Taskbar' })
    .getByRole('button', { name: 'Agent Studio', exact: true })
    .click();
  await expect(app).toBeVisible();
  await app.getByRole('button', { name: 'Close', exact: true }).click();
  await expect(app).toHaveCount(0);
});
test('desktop drag, resize, maximize and mirrored preview', async ({ page }, info) => {
  test.skip(info.project.name === 'mobile', 'Touch windows are full workspace');
  const app = page.getByRole('dialog', { name: 'Agent Studio', exact: true });
  const initial = await app.boundingBox();
  if (!initial) throw new Error('Window missing');
  await app
    .locator('.dos-titlebar')
    .dragTo(page.locator('.dos-desktop'), { targetPosition: { x: 260, y: 100 } });
  const moved = await app.boundingBox();
  expect(moved?.x).not.toBe(initial.x);
  const handle = await app.locator('.dos-resize-se').boundingBox();
  if (!handle) throw new Error('Handle missing');
  await page.mouse.move(handle.x + 6, handle.y + 6);
  await page.mouse.down();
  await page.mouse.move(handle.x + 65, handle.y + 50);
  await page.mouse.up();
  await expect.poll(async () => (await app.boundingBox())!.width).toBeGreaterThan(initial.width);
  await app.getByRole('button', { name: 'Maximize', exact: true }).click();
  await expect(app).toHaveClass(/is-tiled/);
  await app.getByRole('button', { name: 'Restore', exact: true }).click();
  await expect(app).not.toHaveClass(/is-tiled/);
  await page
    .getByRole('navigation', { name: 'Taskbar' })
    .getByRole('button', { name: 'Agent Studio', exact: true })
    .hover();
  await expect(page.locator('.dos-preview-clone .dos-agents')).toBeVisible();
});
test('demo deploy completes and reports a notification', async ({ page }) => {
  await page.getByRole('button', { name: 'Start', exact: true }).click();
  await page.getByRole('textbox', { name: 'Search apps' }).fill('Deploys');
  await page.getByRole('textbox', { name: 'Search apps' }).press('Enter');
  const app = page.getByRole('dialog', { name: 'Deploys', exact: true });
  await app.getByRole('button', { name: 'Deploy', exact: true }).click();
  await expect(app.getByRole('log')).toContainText('Demo deployment complete', { timeout: 12000 });
  await expect(page.locator('.dos-toast')).toContainText('Demo deployment complete');
});

test('personalization changes wallpaper, accent, and taskbar alignment', async ({ page }) => {
  await page.getByRole('button', { name: 'Start', exact: true }).click();
  await page.getByRole('textbox', { name: 'Search apps' }).fill('Settings');
  await page.getByRole('textbox', { name: 'Search apps' }).press('Enter');
  const app = page.getByRole('dialog', { name: 'Settings', exact: true });
  await app.getByRole('button', { name: 'Aurora', exact: true }).click();
  await expect(app.getByRole('button', { name: 'Aurora', exact: true })).toHaveAttribute(
    'aria-pressed',
    'true',
  );
  await app.getByRole('button', { name: 'Accent 262', exact: true }).click();
  await expect(page.locator('.dos')).toHaveCSS('--acc-h', '262');
  await app.getByRole('button', { name: 'Taskbar', exact: true }).click();
  await app.getByRole('button', { name: 'left', exact: true }).click();
  await expect(page.getByRole('navigation', { name: 'Taskbar' })).toHaveClass(/is-left/);
});
test('helpdesk filters select the correct ticket and saves demo replies', async ({ page }) => {
  await page.getByRole('button', { name: 'Start', exact: true }).click();
  await page.getByRole('textbox', { name: 'Search apps' }).fill('Helpdesk');
  await page.getByRole('textbox', { name: 'Search apps' }).press('Enter');
  const app = page.getByRole('dialog', { name: 'Helpdesk', exact: true });
  await app.getByRole('button', { name: 'Pending 1', exact: true }).click();
  await expect(app.getByRole('heading')).toContainText('Seat count wrong');
  await app.getByRole('button', { name: 'Draft with AI', exact: true }).click();
  await expect(app.getByRole('button', { name: 'Save reply', exact: true })).toBeEnabled();
  await app.getByRole('button', { name: 'Save reply', exact: true }).click();
  await expect(page.locator('.dos-toast')).toContainText('Demo reply saved');
  await app.getByRole('button', { name: 'Solved 2', exact: true }).click();
  await expect(app.getByRole('heading')).toContainText('Seat count wrong');
});

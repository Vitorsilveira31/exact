import { test } from 'bun:test';
import { historyGuard } from './build-guards.mjs';

test('the page build refuses a hand-written bridge without its history export', historyGuard, 600_000);

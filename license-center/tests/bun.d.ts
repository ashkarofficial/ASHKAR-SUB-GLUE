declare module 'bun:test' {
  export function describe(name: string, fn: () => void | Promise<void>): void;
  export function test(name: string, fn: () => void | Promise<void>): void;
  export function beforeAll(fn: () => void | Promise<void>): void;
  export function expect<T>(value: T): {
    toBe(expected: unknown): void;
    toEqual(expected: unknown): void;
    toBeTruthy(): void;
    toBeFalsy(): void;
    toContain(item: unknown): void;
    toHaveLength(len: number): void;
    toBeGreaterThan(n: number): void;
    toMatch(re: RegExp): void;
    not: {
      toBe(expected: unknown): void;
      toContain(item: unknown): void;
      toBeNull(): void;
    };
  };
}

declare module 'bun:sqlite' {
  export class Statement<T = Record<string, unknown>> {
    get(...params: unknown[]): T | null;
    all(...params: unknown[]): T[];
    run(...params: unknown[]): { changes: number; lastInsertRowid: number | bigint };
  }

  export class Database {
    constructor(filename?: string);
    exec(sql: string): void;
    prepare<T = Record<string, unknown>>(sql: string): Statement<T>;
    transaction<A extends unknown[], R>(fn: (...args: A) => R): (...args: A) => R;
  }
}

export function search(query: string): { rows: string[] } {
  return { rows: query === "" ? [] : [`${query} 1`] };
}

export function store(query: string): string {
  return query;
}

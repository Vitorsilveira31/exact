export type MarkdownHeading = { level: number; text: string; id: string; start: number; headingEnd: number; end: number };

export type PageInfo = {
  path: string;
  title: string;
  description: string;
  modificationDate: string;
  headings: MarkdownHeading[];
  digest: string;
};

export function pageDetails({ path, title, description, modificationDate, headings }: PageInfo) {
  return JSON.stringify({
    path, title, description, modificationDate,
    headings: headings.map(({ level, text, id }) => ({ level, text, section: id || undefined })),
  });
}

const plain = (heading: string) => heading.replaceAll('`', '').replace(/\s+/g, ' ').trim().toLowerCase();

export function sectionsOf(markdown: string, headings: MarkdownHeading[], section: string): string {
  const slug = section.replace(/^#/, '');
  const byId = headings.find(heading => heading.id && heading.id === slug);
  const name = plain(section);
  return headings.flatMap((heading, index) => {
    if (byId ? heading !== byId : plain(heading.text) !== name) return [];
    const parents: string[] = [];
    let level = heading.level;
    for (let i = index - 1; i >= 0 && level > 1; i--) {
      const earlier = headings[i];
      if (earlier.level >= level) continue;
      parents.unshift(markdown.slice(earlier.start, earlier.headingEnd).trimEnd());
      level = earlier.level;
    }
    return [[...parents, markdown.slice(heading.start, heading.end)].join('\n').trimEnd()];
  }).join('\n\n');
}

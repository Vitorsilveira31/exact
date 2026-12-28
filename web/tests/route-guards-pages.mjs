import {publishedPages} from './support/published-pages.mjs';

const {newPage, publish, published} = publishedPages();

const follow = `  action follow(url: string):
    nav = go(nav, url)
`;

export {newPage, publish, published, follow};

// `copyText` gives an action no result, so the console says why nothing was copied.
function copyText(text){
  new Promise(done=>done(navigator.clipboard.writeText(text))).catch(error=>
    console.error('exact: copyText copied nothing. A browser gives a page its clipboard over HTTPS or on localhost, while the page has the focus.',error));
}

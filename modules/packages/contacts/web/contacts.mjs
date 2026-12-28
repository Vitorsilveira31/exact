const address = ({addressLine, dependentLocality, city, region, postalCode, country}) => ({
  addressLine: [...addressLine ?? []], dependentLocality: dependentLocality ?? "", city: city ?? "",
  region: region ?? "", postalCode: postalCode ?? "", country: country ?? "",
});

// A browser refuses the whole request for one property that it does not offer.
async function explain(contacts, properties, error) {
  if (error?.name !== "TypeError" || !contacts.getProperties) throw error;
  const offered = await contacts.getProperties();
  const missing = [...new Set(properties)].filter(name => !offered.includes(name));
  throw missing.length ? Error(`This browser's contact picker does not offer ${missing.join(" or ")}. Let the person type it instead.`) : error;
}

export function implementation({root}) {
  return {
    selectContacts({properties, multiple}, signal) {
      const {contacts} = root.ownerDocument.defaultView.navigator;
      if (!contacts?.select)
        return Promise.reject(Error("This browser has no contact picker. Let the person type the address or number instead."));
      return new Promise((resolve, reject) => {
        // The page cannot close the browser's picker, so a cancelled call only ignores its answer.
        const cancel = () => reject(Error("Cancelled"));
        if (signal?.aborted) return cancel();
        signal?.addEventListener("abort", cancel, {once: true});
        contacts.select(properties, {multiple: multiple === true})
          .catch(error => explain(contacts, properties, error))
          .then(people => resolve(people.map(person => {
            const chosen = name => properties.includes(name) ? person[name] ?? [] : [];
            return {name: chosen("name"), email: chosen("email"), tel: chosen("tel"), address: chosen("address").map(address)};
          })))
          .catch(reject)
          .finally(() => signal?.removeEventListener("abort", cancel));
      });
    },
  };
}

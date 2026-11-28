# Documentation sources

The public reader is `../Documentation/Documentation.html`. Ship the complete
`Documentation/` directory. It opens directly from disk without Node.js or a server.

Generation requires Node.js 22+ and a built **official CyDoc 0.2.0** checkout or
package from [MrMybal/CyDoc](https://github.com/MrMybal/CyDoc). Do not install an
unverified registry package with the same name. In that checkout, run `npm ci`
and `npm run build`; use a revision whose `package.json` declares version 0.2.0.

From the CyPylor root, pass the location of that built checkout:

```sh
node .CyDocBuild/build.mjs build ../CyDoc
node .CyDocBuild/build.mjs check ../CyDoc
```

Alternatively set `CYDOC_ROOT` or install its locally built package archive into
`.CyDocBuild/node_modules/cydoc`, then run `npm run build` / `npm run check` here.
The wrapper rejects other CyDoc versions. Both commands write the export.

Edit `manual/en/` first and update `revision` when meaning changes. Translate the
corresponding `manual/fr/` page completely, retain IDs and anchors, and advance
`sourceRevision`. Run both commands and open the exported HTML to inspect navigation,
search, language switching and narrow layouts. Never edit the generated bundles.
Keep working notes in the ignored `internal/` directory, outside the manual.

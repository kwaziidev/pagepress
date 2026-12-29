# pagepress

A lightweight Markdown preview tool that opens your document in a browser with clean A4 pages, lets you fully customize the rendering style, and exports PDFs that match what you see.

## Table of Contents

- [Why pagepress](#why-pagepress)
- [Features](#features)
- [Quick Start](#quick-start)
- [Usage](#usage)
  - [Preview a Markdown File](#preview-a-markdown-file)
  - [Preview Piped Text](#preview-piped-text)
  - [Use a Custom Style](#use-a-custom-style)
  - [Preview Copied Text](#preview-copied-text)
  - [Copy Text as a PDF File](#copy-text-as-a-pdf-file)
  - [Export a PDF Manually](#export-a-pdf-manually)
  - [Command Options](#command-options)

## Why pagepress

Most Markdown preview tools show a generic web page and produce an unrelated PDF. pagepress treats **custom rendering styles** and **PDF export** as its core features:

- Your style controls how the Markdown is rendered—typography, headings, paragraphs, tables, colors, spacing, headers, footers, and watermarks.
- The browser preview and the exported PDF use the same style and the same A4 layout, so your document looks consistent everywhere.

## Features

- **Custom rendering styles**: fully control how your Markdown looks with a theme—fonts, headings, paragraphs, lists, tables, quotes, colors, spacing, page headers, footers, and watermarks.
- **A4 preview and PDF export**: view your document as A4 pages and export it to PDF with the exact same layout and style.
- **Live Markdown preview**: open a Markdown file in your browser and see changes as soon as you save it.
- **Clipboard preview**: copy Markdown text and preview it immediately in the browser.
- **Direct PDF copy**: automatically turn copied text into a PDF with your chosen style and place the PDF file on your clipboard, ready to paste.

## Quick Start

Preview a Markdown file with the example style:

```bash
pagepress --style themes/default.css document.md
```

The browser opens automatically. Edit and save `document.md` to see the preview update instantly.

## Usage

### Preview a Markdown File

```bash
pagepress document.md
```

- The browser opens automatically.
- Saving the Markdown file refreshes the preview immediately.
- Press `Ctrl+C` in the terminal to exit.

### Preview Piped Text

You can also send Markdown to pagepress through a pipe:

```bash
cat document.md | pagepress
```

You can combine piping with a custom style:

```bash
cat document.md | pagepress --style themes/default.css
```

The content is shown in the browser with the same A4 layout and style options. Press `Ctrl+C` in the terminal to exit.

### Use a Custom Style

```bash
pagepress --style themes/default.css document.md
# or
pagepress -s themes/default.css document.md
```

A style file lets you customize how your document is rendered:

- Typography, headings, paragraphs, lists, tables, and quotes
- Colors, spacing, and page layout details
- Page headers, footers, and watermarks

The same style is applied to the browser preview and the exported PDF. Styles are loaded at startup, so restart pagepress after changing a style file.

### Preview Copied Text

```bash
pagepress --clipboard
# or
pagepress -c
```

An empty preview page opens in the browser. Copy any Markdown text, and it appears in the preview automatically.

You can also combine clipboard mode with a Markdown file:

```bash
pagepress -c --style themes/default.css document.md
```

The file is shown first; after that, copied text replaces the current preview.

### Copy Text as a PDF File

This option works together with clipboard mode:

```bash
pagepress --clipboard --copy-pdf
# or
pagepress -c -p
```

Copy some Markdown text, and pagepress will:

1. Update the browser preview.
2. Create a PDF of the content using your chosen style.
3. Put the PDF file on your clipboard.

You can then paste the PDF directly as a file wherever file pasting is supported.

### Export a PDF Manually

Click **Export PDF** in the top-right corner of the preview page and save as PDF from the browser print dialog.

For the best result:

- Choose **A4** paper.
- Set margins to **None**.
- Turn off browser **headers and footers**.

### Command Options

| Option | Description |
| --- | --- |
| `-s, --style <style.css>` | Use a custom rendering style / theme |
| `-c, --clipboard` | Preview copied text in the browser |
| `-p, --copy-pdf` | With `--clipboard`: export copied text to PDF and put the PDF file on the clipboard |

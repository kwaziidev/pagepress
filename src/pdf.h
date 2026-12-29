#ifndef PDF_H
#define PDF_H

#include <stddef.h>

// Fill out with the path used for clipboard-generated PDF files.
void pdf_output_path(char *out, size_t size);

// Render url to out_path using an installed headless Chromium browser.
// Returns 0 on success and -1 on failure.
int pdf_export_url(const char *url, const char *out_path);

#endif

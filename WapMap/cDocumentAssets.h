#pragma once
#include <string>

struct DocumentData;

void InitializeEmptyDocumentAssets(DocumentData* document, const std::string& directory, const std::string& filename);
// Asset jobs run cooperatively on the render thread; no GPU work runs on workers.
void StartDocumentAssetLoading(DocumentData* document);
void AdvanceDocumentAssetLoading(DocumentData* document);
void CancelDocumentAssetLoading(DocumentData* document);
void DeleteDocumentAssets(DocumentData* document);


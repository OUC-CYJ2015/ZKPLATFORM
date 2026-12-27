#pragma once
#include "ProjectDocumentService.h"

namespace ZKApp::ProjectStore
{
bool write(const QString& path, const ZKDocument& doc, const QString& previous,
           const QSet<QString>& changes, QString& revision, QString* error);
bool read(const QString& path, ProjectPage& page, int limit, QString* error);
}

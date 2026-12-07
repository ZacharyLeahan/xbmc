// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
class CFileItem;
class CFileItemList;

void AuditGameMedia(const CFileItemList& view);
void RepairGamePreviews(const CFileItem& selected, const CFileItemList& view, bool batch);

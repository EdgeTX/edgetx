/*
 * Copyright (C) EdgeTX
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#pragma once

// COLORLCD view of the prompts (see prompts.h). Called once per perMain()
// tick, after promptsRun() and before MainWindow::run(): opens the dialog of
// the shown prompt, closes it when another prompt takes the screen or its
// owner closes it, and reports the user's answer.
void promptViewSync();

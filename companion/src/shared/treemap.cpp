/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

#include "treemap.h"

bool TreeMap::addChild(Node * parent, Node * child) {
  if (!parent || !child)
    return false;

  if (createsCycle(parent, child)) {
    std::cerr << "Error: Circular reference detected! parent: " << parent->id << " child: " << child->id << "\n";
    return false;
  }

  child->parent = parent;
  parent->children.push_back(child);
  return true;
}

// Returns true if adding 'child' under 'parent' creates a cycle
bool TreeMap::createsCycle(const Node * parent, const Node * child) {
  if (!parent || !child)
    return false;

  // Walk up the tree from the target parent to the root
  const Node* current = parent;

  while (current != nullptr) {
    if (current->id == child->id)
        return true; // 'child' is an ancestor of 'parent'

    current = current->parent;
  }

  return false;
}

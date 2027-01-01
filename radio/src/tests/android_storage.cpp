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

#if defined(__linux__)

// Only the Android app has it, so it is not in the simulator libraries
#include "targets/simu/android_storage.cpp"

#include <gtest/gtest.h>
#include <stdlib.h>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <vector>

namespace fs = std::filesystem;

class FakeHost : public StorageHost
{
 public:
  std::string path;
  bool mounted = true;
  bool permission = true;
  int questions = 0;
  std::vector<std::string> pages;
  // The user: gets the text, returns the button
  std::function<Answer(const std::string&)> user;

  std::string filesPath() override { return path; }
  bool isMounted() override { return mounted; }
  bool hasPermission() override { return permission; }
  void askPermission() override { questions++; }
  Answer ask(const std::string& text) override
  {
    EXPECT_NE(text.find("The radio goes on with its last model. RF can be on, "
                        "and there are no alarms."),
              std::string::npos)
        << text;
    pages.push_back(text);
    return user ? user(text) : QUIT;
  }
};

class AndroidStorage : public testing::Test
{
 protected:
  fs::path root;
  fs::path files;
  FakeHost host;
  std::string opened;
  int version = 28;

  void SetUp() override
  {
    std::string name = testing::TempDir() + "storageXXXXXX";
    ASSERT_TRUE(mkdtemp(name.data()));
    root = name;
    files = root / "Android/data/org.edgetx.radio/files";
    fs::create_directories(files);
    host.path = files;
  }

  void TearDown() override
  {
    // Also what a test has made unreadable
    std::error_code error;
    for (const auto& p : {root, folder(), files})
      fs::permissions(p, fs::perms::owner_all, error);
    fs::remove_all(root);
  }

  fs::path folder() { return root / "EdgeTX"; }

  bool open()
  {
    opened.clear();
    const bool result = openAndroidStorage(host, version, opened);
    EXPECT_EQ(result, !opened.empty());
    return result;
  }

  void expectUses(const fs::path& path)
  {
    ASSERT_TRUE(open()) << (host.pages.empty() ? "" : host.pages.back());
    EXPECT_EQ(opened, path);
    EXPECT_TRUE(fs::is_directory(path));
  }

  // The page comes, and no folder is made
  void expectPage(const std::string& text)
  {
    const bool before = fs::is_directory(folder());
    host.user = nullptr;
    host.pages.clear();
    EXPECT_FALSE(open());
    ASSERT_EQ(host.pages.size(), 1u);
    EXPECT_EQ(host.pages[0].find(text), 0u) << host.pages[0];
    EXPECT_EQ(fs::is_directory(folder()), before);
  }

  // Only the time makes the storage ready, not the user
  void expectGoesOnByItself(const std::function<void()>& makeReady)
  {
    int count = 0;
    host.user = [&](const std::string&) {
      if (++count == 3) makeReady();
      return count < 5 ? StorageHost::NONE : StorageHost::QUIT;
    };
    expectUses(folder());
    EXPECT_EQ(count, 3);
  }
};

TEST_F(AndroidStorage, MakesTheFolderOnce)
{
  expectUses(folder());
  std::ofstream(folder() / "file") << "content";
  expectUses(folder());
  EXPECT_TRUE(fs::exists(folder() / "file"));
  EXPECT_TRUE(host.pages.empty());
  EXPECT_EQ(host.questions, 0);
}

TEST_F(AndroidStorage, NotAFolder)
{
  std::ofstream(folder()) << "a file";
  expectPage("/sdcard/EdgeTX is not a folder. Rename it.");
  expectGoesOnByItself([&] { fs::rename(folder(), root / "other"); });
}

TEST_F(AndroidStorage, FolderCannotBeMade)
{
  if (!geteuid()) GTEST_SKIP() << "root can write everywhere";
  fs::permissions(root, fs::perms::owner_read | fs::perms::owner_exec);
  expectPage("The folder could not be made.\n" + folder().string() +
             ": Permission denied");
}

TEST_F(AndroidStorage, Permission)
{
  host.permission = false;
  expectPage(
      "EdgeTX needs access to its files in /sdcard/EdgeTX. Allow \"Storage\" "
      "for EdgeTX in the settings of Android.");
  EXPECT_EQ(host.questions, 1);

  // Only "Again" asks once more. The page goes away by itself.
  host.questions = 0;
  int count = 0;
  host.user = [&](const std::string&) {
    count++;
    if (count == 5) host.permission = true;
    return count == 3 ? StorageHost::AGAIN : StorageHost::NONE;
  };
  expectUses(folder());
  EXPECT_EQ(count, 5);
  EXPECT_EQ(host.questions, 2);
}

TEST_F(AndroidStorage, NotReady)
{
  host.mounted = false;
  expectPage(TEXT_NOT_NOW);
  expectGoesOnByItself([&] { host.mounted = true; });
}

TEST_F(AndroidStorage, NoPathYet)
{
  for (const char* path : {"", "/files", "/x/Android/data/a/files"}) {
    host.path = path;
    expectPage(TEXT_NOT_NOW);
  }
  host.path = root;  // there, but not in Android/data
  expectPage(TEXT_NOT_NOW);
  expectGoesOnByItself([&] { host.path = files; });
}

TEST_F(AndroidStorage, PlaceOfTheAppIsNotThereYet)
{
  fs::remove_all(files);
  expectPage(TEXT_NOT_NOW);
  expectGoesOnByItself([&] { fs::create_directories(files); });
}

TEST_F(AndroidStorage, UnreadableIsNotMissing)
{
  if (!geteuid()) GTEST_SKIP() << "root can read everything";
  expectUses(folder());
  for (const auto& place : {root, files, folder()}) {
    fs::permissions(place, fs::perms::none);
    host.user = nullptr;
    host.pages.clear();
    EXPECT_FALSE(open()) << place;
    ASSERT_EQ(host.pages.size(), 1u);
    EXPECT_EQ(host.pages[0].find(TEXT_NOT_NOW), 0u) << host.pages[0];
    fs::permissions(place, fs::perms::owner_all);
  }
}

TEST_F(AndroidStorage, OwnFolderFromAndroid10)
{
  version = 29;
  host.permission = false;
  expectUses(files);
  EXPECT_FALSE(fs::exists(folder()));
  EXPECT_EQ(host.questions, 0);
}

#endif

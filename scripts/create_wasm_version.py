#!/usr/bin/env python3
"""
Creates the source code of the WebAssembly version of Hometrainer,
that runs in a web browser.

The regular code of this repository is for the desktop only.
This script changes that code, in place, to create the WebAssembly version.
Only run it on a fresh checkout, just before building the WebAssembly version,
for example on GitHub Actions. Never commit its result.

Usage, from the root of this repository:

  python3 scripts/create_wasm_version.py

Differences of the WebAssembly version:

 * In a web browser, dialogs cannot block (QDialog::exec cannot be used)
 * Files are uploaded from the computer of the user one at a time,
   to the current folder (that is kept in memory)
 * Files created are downloaded to the computer of the user
 * The example exercises are in the current folder,
   so these can be selected directly
"""
import sys


def replace(filename: str, old: str, new: str) -> None:
    """Replace the one occurrence of 'old' by 'new' in a file"""
    with open(filename, encoding="utf-8") as f:
        text = f.read()
    n = text.count(old)
    if n != 1:
        sys.exit(
            f"Error: expected the following text once in '{filename}', "
            f"found it {n} times:\n{old}"
        )
    with open(filename, "w", encoding="utf-8") as f:
        f.write(text.replace(old, new))


# Emscripten has its own warnings
replace(
    "ToolHometrainer.pri",
    "  QMAKE_CXXFLAGS += -Werror\n",
    "",
)

# Start in the in-memory folder with the example exercises,
# as a frameless window that is the web page
replace(
    "qtmain.cpp",
    '#include <QApplication>\n',
    '#include <QApplication>\n#include <QDir>\n\n#include "hometrainerresources.h"\n',
)
replace(
    "qtmain.cpp",
    "  ribi::QtHometrainerMenuDialog w;\n",
    """  //In a web browser, files are kept in memory.
  //Put the example exercises there, so they can be used directly
  QDir().mkpath("/hometrainer");
  QDir::setCurrent("/hometrainer");
  const ribi::HometrainerResources resources;

  ribi::QtHometrainerMenuDialog w;
  //The web page is the window: no title bar, top-left of the canvas
  w.setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
  w.move(0, 0);
""",
)

# Helper functions: upload and download files
replace(
    "qthometrainerhelper.h",
    "///Let the user select an exercise.\n",
    """///Download a file to the computer of the user
void DownloadFile(const std::string& filename);

///Let the user select an exercise.
""",
)
replace(
    "qthometrainerhelper.cpp",
    '#include "hometrainerhelper.h"\n',
    '#include "hometrainerhelper.h"\n#include "hometrainerresources.h"\n',
)
replace(
    "qthometrainerhelper.cpp",
    "void ribi::OpenExercise(",
    """void ribi::DownloadFile(const std::string& filename)
{
  QFile f(QString::fromStdString(filename));
  if (!f.open(QIODevice::ReadOnly)) return;
  QFileDialog::saveFileContent(f.readAll(), QString::fromStdString(GetFileBasename(filename)));
}

void ribi::OpenExercise(""",
)
replace(
    "qthometrainerhelper.cpp",
    """  const QString filter = "Hometrainer exercises (*.txt);;All files (*)";
  OpenFile(parent, caption, filter, on_opened);
}""",
    """  const QString filter = "Hometrainer exercises (*.txt);;All files (*)";
  //The example exercises are in the current folder
  const QString upload = "Upload an exercise from your computer...";
  QStringList items;
  for (const auto& s: HometrainerResources().GetExercises()) { items.push_back(QString::fromStdString(s)); }
  items.push_back(upload);

  QInputDialog * const d = new QInputDialog(parent);
  d->setAttribute(Qt::WA_DeleteOnClose);
  d->setWindowTitle("Hometrainer");
  d->setLabelText(caption);
  d->setComboBoxItems(items);
  d->setComboBoxEditable(false);
  QObject::connect(d, &QInputDialog::textValueSelected, d,
    [parent, caption, filter, upload, on_opened](const QString& item)
    {
      if (item == upload)
      {
        OpenFile(parent, caption, filter, on_opened);
        return;
      }
      on_opened(item.toStdString());
    }
  );
  d->open();
}""",
)
replace(
    "qthometrainerhelper.cpp",
    """  const QString filename = QFileDialog::getOpenFileName(parent, caption, QString(), filter);
  if (!filename.isEmpty()) on_opened(filename.toStdString());
}""",
    """  //Upload the file to the current folder
  QFileDialog::getOpenFileContent(filter,
    [on_opened](const QString& filename, const QByteArray& content)
    {
      if (filename.isEmpty()) return;
      const QString local_filename = QString::fromStdString(GetFileBasename(filename.toStdString()));
      QFile f(local_filename);
      if (!f.open(QIODevice::WriteOnly)) return;
      f.write(content);
      f.close();
      on_opened(local_filename.toStdString());
    }
  );
  (void)parent;
  (void)caption;
}""",
)
replace(
    "qthometrainerhelper.cpp",
    """  const QStringList filenames = QFileDialog::getOpenFileNames(parent, caption, QString(), filter);
  if (filenames.isEmpty()) return;
  std::vector<std::string> v;
  for (const auto& s: filenames) { v.push_back(s.toStdString()); }
  on_opened(v);
}""",
    """  //Only one file can be uploaded at a time
  OpenFile(parent, caption, filter,
    [on_opened](const std::string& filename) { on_opened( { filename } ); }
  );
}""",
)
replace(
    "qthometrainerhelper.cpp",
    """  const QString filename = QFileDialog::getSaveFileName(
    parent, caption, QString::fromStdString(default_filename), filter
  );
  if (filename.isEmpty()) return;
  try
  {
    SaveContainer(lines, filename.toStdString());
    on_saved(filename.toStdString());
  }
  catch (std::exception& e)
  {
    ShowMessage(parent, e.what(), QMessageBox::Warning);
  }
}""",
    """  //Save it locally, then download it
  const std::string filename = GetFileBasename(default_filename);
  SaveContainer(lines, filename);
  DownloadFile(filename);
  on_saved(filename);
  (void)parent;
  (void)caption;
  (void)filter;
}""",
)

# The test results are downloaded when the test is done
replace(
    "qthometrainermaindialog.cpp",
    """        ShowMessage(parentWidget(), "Test done. Your results are saved to '"
          + QString::fromStdString(filename) + "'. Hand in this file to your teacher."
        );""",
    """        ShowMessage(parentWidget(), "Test done. Your results are downloaded as '"
          + QString::fromStdString(GetFileBasename(filename)) + "'. Hand in this file to your teacher."
        );
        DownloadFile(filename);""",
)

# The example exercises are always available;
# the results of a test are kept in memory and downloaded when done
replace(
    "qthometrainermenudialog.cpp",
    """  UpdateButtons();
}

ribi::QtHometrainerMenuDialog::~QtHometrainerMenuDialog()""",
    """  ui->button_create_examples->setVisible(false);
  UpdateButtons();
}

ribi::QtHometrainerMenuDialog::~QtHometrainerMenuDialog()""",
)
replace(
    "qthometrainermenudialog.cpp",
    """      const std::string folder = QFileDialog::getExistingDirectory(
        this, "Please select the folder to save your results in",
        QString::fromStdString(GetPath(m_test_filename))
      ).toStdString();
      if (folder.empty()) return;""",
    """      const std::string folder = QDir::currentPath().toStdString();""",
)
replace(
    "qthometrainermenudialog.cpp",
    """      if (IsRegularFile(session.m_results_filename))
      {
        const auto answer = QMessageBox::question(this, "Hometrainer",
          QString("The file '") + session.m_results_filename.c_str() + "' already exists. Overwrite it?"
        );
        if (answer != QMessageBox::Yes) return;
      }
""",
    "",
)

# Test results are uploaded one at a time, and the scores are downloaded
replace(
    "qthometrainerscoretestsdialog.cpp",
    """  ui->setupUi(this);
""",
    """  ui->setupUi(this);
  ui->button_select->setText("Add test results");
""",
)
replace(
    "qthometrainerscoretestsdialog.cpp",
    """        SaveContainer(questions, questions_filename);""",
    """        SaveContainer(questions, questions_filename);
        DownloadFile(questions_filename);""",
)
replace(
    "qthometrainerscoretestsdialog.cpp",
    """      SetFilenames(filenames);""",
    """      std::vector<std::string> v = m_filenames;
      for (const auto& filename: filenames)
      {
        if (std::find(v.begin(), v.end(), filename) == v.end()) v.push_back(filename);
      }
      SetFilenames(v);""",
)

print("Created the source code of the WebAssembly version")

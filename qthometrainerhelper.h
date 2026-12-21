#ifndef QTHOMETRAINERHELPER_H
#define QTHOMETRAINERHELPER_H

#include <functional>
#include <string>
#include <vector>

#include <QMessageBox>
#include <QString>

class QDialog;
class QWidget;

namespace ribi {

///Helper functions for the Qt dialogs.
///
///These functions do not block and call a function when done.
///This allows scripts/create_wasm_version.py to create
///a version that runs in a web browser (the WebAssembly version),
///where dialogs cannot block.

///Ask the user for a whole number.
///'on_selected' is only called if the user clicks OK
void AskInt(
  QWidget * const parent,
  const QString& label,
  const int value,
  const std::function<void(int)>& on_selected
);

///Ask the user for a text.
///'on_selected' is only called if the user clicks OK
void AskText(
  QWidget * const parent,
  const QString& label,
  const std::function<void(const QString&)>& on_selected
);

///Let the user select an exercise.
///'on_opened' is called with the filename of the exercise
void OpenExercise(
  QWidget * const parent,
  const std::function<void(const std::string&)>& on_opened
);

///Let the user select a file.
///'on_opened' is called with the filename
void OpenFile(
  QWidget * const parent,
  const QString& caption,
  const QString& filter,
  const std::function<void(const std::string&)>& on_opened
);

///Let the user select one or more files.
///'on_opened' is called with the filenames
void OpenFiles(
  QWidget * const parent,
  const QString& caption,
  const QString& filter,
  const std::function<void(const std::vector<std::string>&)>& on_opened
);

///Let the user save lines to a file.
///'default_filename' is the suggested filename, possibly with a path.
///'on_saved' is called with the filename when saved
void SaveFile(
  QWidget * const parent,
  const QString& caption,
  const std::string& default_filename,
  const QString& filter,
  const std::vector<std::string>& lines,
  const std::function<void(const std::string&)>& on_saved = [](const std::string&) {}
);

///Show a dialog without blocking. The dialog is deleted when closed
void ShowDialog(QDialog * const dialog);

///Show a message without blocking
void ShowMessage(
  QWidget * const parent,
  const QString& text,
  const QMessageBox::Icon icon = QMessageBox::Information
);

} //~namespace ribi

#endif // QTHOMETRAINERHELPER_H

// Extra tests, to test the code that the tests in the classes do not reach,
// such as the command-line dialogs, the error handling, the user interface
// and the code for the WebAssembly version.
// Called by testmain.cpp
#include <cassert>
#include <cstdio>
#include <deque>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QImage>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QTimer>

#include "encranger.h"
#include "hometrainerhelper.h"
#include "hometrainermaindialog.h"
#include "hometrainermenudialog.h"
#include "hometrainerprintabletest.h"
#include "hometrainerresources.h"
#include "hometrainertestfile.h"
#include "hometrainertestresults.h"
#include "multiplechoicequestion.h"
#include "multiplechoicequestiondialog.h"
#include "openquestion.h"
#include "openquestiondialog.h"
#include "openquestiondialogfactory.h"
#include "openquestionfactory.h"
#include "qthometrainercreateprintabletestdialog.h"
#include "qthometrainercreatetestdialog.h"
#include "qthometrainerhelper.h"
#include "qthometrainermaindialog.h"
#include "qthometrainermenudialog.h"
#include "qthometrainerscoretestsdialog.h"
#include "qtmultiplechoicequestiondialog.h"
#include "qtopenquestiondialog.h"
#include "question.h"
#include "questiondialog.h"

namespace ribi {
void TestHometrainerExtra();
} //~namespace ribi

namespace {

using namespace ribi;

///Check that a statement throws
template <class T>
bool Throws(const T& f)
{
  try { f(); }
  catch (std::exception&) { return true; }
  return false;
}

///Run a command-line dialog with the text that the user types in
int Execute(const std::vector<std::string>& args, const std::string& user_input)
{
  std::istringstream input(user_input);
  std::streambuf * const old_cin = std::cin.rdbuf(input.rdbuf());
  const int error = HometrainerMenuDialog().Execute(args);
  std::cin.rdbuf(old_cin);
  return error;
}

///A question that is neither an open question nor a multiple choice question
struct OtherQuestion : public Question
{
  OtherQuestion() : Question("-", "1+1=", { "2" }) {}
  std::unique_ptr<Question> Clone() const override { return std::make_unique<OtherQuestion>(); }
  std::vector<std::string> ToLines() const noexcept override { return { ToStr() }; }
  std::string ToStr() const noexcept override { return "-,1+1=,2"; }
};

///A question dialog that does not check for a second answer itself
struct SimpleQuestionDialog : public QuestionDialog
{
  SimpleQuestionDialog() : m_question("-", "1+1=", { "2" }) {}
  const Question& GetQuestion() const noexcept override { return m_question; }
  void Submit(const std::string& s) override { SetIsCorrect(s == "2"); }
  std::string ToStr() const noexcept override { return m_question.ToStr(); }
  private:
  const OpenQuestion m_question;
};

//What to do with the next dialogs that pop up.
//A dialog that is not expected is closed
std::deque<std::function<void(QWidget*)>> actions;

///Select a file or folder in the next file dialog
void SelectFile(const std::string& filename)
{
  actions.push_back(
    [filename](QWidget * const w)
    {
      QFileDialog * const d = dynamic_cast<QFileDialog*>(w);
      assert(d);
      d->findChild<QLineEdit*>("fileNameEdit")->setText(
        QDir::current().absoluteFilePath(QString::fromStdString(filename))
      );
      static_cast<QDialog*>(d)->accept();
    }
  );
}

///Select a folder in the next file dialog
void SelectFolder(const std::string& folder)
{
  actions.push_back(
    [folder](QWidget * const w)
    {
      QFileDialog * const d = dynamic_cast<QFileDialog*>(w);
      assert(d);
      d->findChild<QLineEdit*>("fileNameEdit")->setText(
        QDir::current().absoluteFilePath(QString::fromStdString(folder))
      );
      static_cast<QDialog*>(d)->accept();
    }
  );
}

///Cancel the next dialog
void Cancel()
{
  actions.push_back([](QWidget * const w) { w->close(); });
}

///Enter a number in the next input dialog
void EnterInt(const int i)
{
  actions.push_back(
    [i](QWidget * const w)
    {
      QInputDialog * const d = dynamic_cast<QInputDialog*>(w);
      assert(d);
      d->setIntValue(i);
      d->accept();
    }
  );
}

///Enter a text or select an item in the next input dialog
void EnterText(const std::string& s)
{
  actions.push_back(
    [s](QWidget * const w)
    {
      QInputDialog * const d = dynamic_cast<QInputDialog*>(w);
      assert(d);
      d->setTextValue(QString::fromStdString(s));
      d->accept();
    }
  );
}

///Click a button in the next message box
void ClickButton(const QMessageBox::StandardButton button)
{
  actions.push_back(
    [button](QWidget * const w)
    {
      QMessageBox * const d = dynamic_cast<QMessageBox*>(w);
      assert(d);
      d->button(button)->click();
    }
  );
}

///Is an action about to be done?
bool is_handling{false};

///Handle the dialogs that pop up
void HandleDialogs()
{
  if (is_handling) return;
  QWidget * w = QApplication::activeModalWidget();
  //QFileDialog::getOpenFileContent shows a file dialog that is not modal
  for (QWidget * const t: QApplication::topLevelWidgets())
  {
    if (!w && t->isVisible() && dynamic_cast<QFileDialog*>(t)) w = t;
  }
  if (!w || !w->isVisible()) return;
  if (actions.empty())
  {
    //Close it in a new timer event, as closing may open a new dialog that blocks
    is_handling = true;
    const QPointer<QWidget> p(w);
    QTimer::singleShot(0, [p]() { is_handling = false; if (p) p->close(); });
    return;
  }
  const auto action = actions.front();
  actions.pop_front();
  //Do the action in a new timer event, as the action may open a new dialog
  //that blocks, which would block this timer
  is_handling = true;
  const QPointer<QWidget> p(w);
  QTimer::singleShot(0,
    [p, action]()
    {
      is_handling = false;
      if (p) action(p);
    }
  );
}

///Is there a dialog shown, that needs to be handled?
bool IsDialogShown()
{
  if (QApplication::activeModalWidget()) return true;
  for (QWidget * const t: QApplication::topLevelWidgets())
  {
    if (t->isVisible() && dynamic_cast<QFileDialog*>(t)) return true;
  }
  return false;
}

///Process events until all expected dialogs are handled and closed
void WaitForDialogs()
{
  QElapsedTimer t;
  t.start();
  while (t.elapsed() < 10000)
  {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    if (actions.empty() && !IsDialogShown()) break;
  }
  //Process the events that close the dialogs
  QCoreApplication::processEvents();
  assert(actions.empty());
}

void Click(QWidget& parent, const std::string& name)
{
  QAbstractButton * const button = parent.findChild<QAbstractButton*>(name.c_str());
  assert(button);
  button->click();
  WaitForDialogs();
}

void PressKey(QWidget& w, const Qt::Key key)
{
  QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier);
  QApplication::sendEvent(&w, &e);
}

///Create an exercise, returns its filename
std::string CreateExercise()
{
  const std::string filename = "extra_exercise.txt";
  SaveContainer(HometrainerMenuDialog().GetExample(), filename);
  return filename;
}

///Create a file that cannot be read.
///Note that the root user can still read it
void CreateUnreadableFile()
{
  QFile::remove("extra_unreadable.txt");
  SaveContainer(HometrainerMenuDialog().GetExample(), "extra_unreadable.txt");
  QFile::setPermissions("extra_unreadable.txt", QFileDevice::Permissions());
}

void TestHelper()
{
  //ASCII art of a wide and a tall image
  {
    QImage wide(200, 10, QImage::Format_RGB32);
    wide.fill(Qt::white);
    wide.save("extra_wide.png");
    const auto v = ImageToAsciiArt("extra_wide.png", 40, 10);
    assert(!v.empty());
    assert(v[0].size() == 40);
    QImage tall(10, 200, QImage::Format_RGB32);
    tall.fill(Qt::black);
    tall.save("extra_tall.png");
    const auto w = ImageToAsciiArt("extra_tall.png", 40, 10);
    assert(w.size() == 10);
    assert(ImageToAsciiArt("extra_absent.png").empty());
  }
  assert(Throws([](){ FileToVector("extra_absent.txt"); }));
  assert(Throws([](){ SaveContainer( { "a" }, "extra_absent_folder/a.txt"); }));
}

void TestQuestions()
{
  //Invalid questions
  assert(Throws([](){ OpenQuestion("-", "", { "2" }); }));
  assert(Throws([](){ OpenQuestion("-", "1+1=", { }); }));
  assert(Throws([](){ MultipleChoiceQuestion("-", "1+1=", "2", { }); }));
  assert(!MultipleChoiceQuestion::GetVersion().empty());
  assert(!MultipleChoiceQuestion::GetVersionHistory().empty());

  //Comparing open questions
  const OpenQuestion a("-", "1+1=", { "2" });
  const OpenQuestion b("-", "1+2=", { "3" });
  assert(a == a);
  assert(a != b);

  //Writing a question to a stream
  {
    std::stringstream s;
    s << a;
    assert(!s.str().empty());
  }

  //Dialogs
  {
    const OpenQuestionDialog d = OpenQuestionDialogFactory().Create("-", "1+1=", { "2" });
    assert(d.GetQuestion().GetQuestion() == "1+1=");
  }
  {
    MultipleChoiceQuestionDialog d("-,1+1=,2,3");
    assert(!d.ToStr().empty());
    assert(Throws([&d](){ d.IsAnswerCorrect(); }));
    d.Submit("0");
    assert(Throws([&d](){ d.Submit("0"); }));
  }

  {
    SimpleQuestionDialog d;
    d.Submit("2");
    assert(Throws([&d](){ d.Submit("2"); }));
  }

  //Tests need at least one question
  assert(Throws([](){ CreateTest(HometrainerMenuDialog().GetExample(), 0, 42); }));
  assert(Throws([](){ CreatePrintableTest(HometrainerMenuDialog().GetExample(), 0, PrintableTestFormat::text); }));
}

void TestMainDialog()
{
  const std::vector<std::shared_ptr<const Question>> questions = {
    std::make_shared<MultipleChoiceQuestion>("-,1+1=,2,3"),
    OpenQuestionFactory().Create("-,1+1=,2").Clone()
  };
  assert(Throws([](){ HometrainerMainDialog(std::vector<std::shared_ptr<const Question>>()); }));
  assert(Throws([](){ CreateQuestionDialog(OtherQuestion()); }));

  //A test that is done cannot be answered anymore
  {
    HometrainerTestSession session;
    session.m_username = "Jane";
    session.m_key = 42;
    session.m_results_filename = "extra_jane.txt";
    HometrainerMainDialog d(std::vector<std::shared_ptr<const Question>>( { questions[0] } ), session);
    d.RegisterAnswer(true);
    assert(d.IsDone());
    assert(Throws([&d](){ d.RegisterAnswer(true); }));
  }
}

void TestMenuDialog()
{
  const std::string exercise = CreateExercise();
  HometrainerMenuDialog d;
  assert(Execute( { "Hometrainer" }, "") == 1);
  {
    const char * const argv[] = { "Hometrainer", "--about" };
    assert(ConvertArguments(2, argv).size() == 2);
  }
  assert(Execute( { "Hometrainer", "--about" }, "") == 0);
  assert(Execute( { "Hometrainer", "--key", "abc", "--create-test" }, "") == 1);
  assert(Execute( { "Hometrainer", "--key", "1x", "--create-test" }, "") == 1);
  assert(Execute( { "Hometrainer", "--file" }, "") == 1);
  assert(Execute( { "Hometrainer", "--file", "extra_absent.txt" }, "") == 1);

  //Create the examples in a folder
  {
    QDir().mkdir("extra_examples");
    QDir::setCurrent("extra_examples");
    assert(Execute( { "Hometrainer", "--example" }, "") == 0);
    QDir::setCurrent("..");
  }

  //Do an exercise: answer wrong, give an invalid answer, answer correctly, then quit
  {
    const std::string filename = "extra_1plus1.txt";
    SaveContainer( { GetHometrainerHeader(), "-,1+1=,2/two" }, filename);
    assert(Execute( { "Hometrainer", filename }, "3\n2\n\n") == 0);
    SaveContainer( { GetHometrainerHeader(), "-,1+1=,2,3" }, filename);
    assert(Execute( { "Hometrainer", filename }, "nonsense\n1\n") == 0);
    SaveContainer( { GetHometrainerHeader(), "-,1+1=,2/two,3" }, filename);
    assert(Execute( { "Hometrainer", filename }, "1\n") == 0);
  }

  //Take a test
  const std::string test = "extra_test.txt";
  assert(Execute( { "Hometrainer", "--create-test", exercise, "--key", "42", "--questions", "2", "--output", test }, "") == 0);
  assert(Execute( { "Hometrainer", "--take-test", test, "--key", "42" }, "") == 1);
  assert(Execute( { "Hometrainer", "--take-test", test, "--key", "42", "--name", "Jane Doe" }, "1\n1\n") == 0);
  assert(IsRegularFile("Jane Doe.txt"));
  assert(Execute( { "Hometrainer", "--take-test", test, "--key", "42", "--name", "John Doe", "--output", "extra_john.txt" }, "\n") == 0);

  //Score tests
  assert(Execute( { "Hometrainer", "--score-tests", "--key", "42" }, "") == 1);
  assert(Execute( { "Hometrainer", "--score-tests", "--key", "42", "Jane Doe.txt" }, "") == 0);
  assert(Execute( { "Hometrainer", "--score-tests", "--key", "42", "Jane Doe.txt", "--output", "extra_scores.csv" }, "") == 0);
  assert(IsRegularFile("extra_scores.csv"));

  //Printable tests
  assert(Execute( { "Hometrainer", "--create-printable-test", exercise, "--output", "extra_printable.txt", "--format", "pdf" }, "") == 1);
  assert(Execute( { "Hometrainer", "--create-printable-test", exercise, "--output", "extra_printable.txt", "--format", "text" }, "") == 0);
}

void TestQtQuestionDialogs()
{
  //An image that cannot be found, a small image and a large image
  {
    QImage small(10, 10, QImage::Format_RGB32);
    small.fill(Qt::red);
    small.save("extra_small.png");
    QImage large(400, 400, QImage::Format_RGB32);
    large.fill(Qt::blue);
    large.save("extra_large.png");
  }
  for (const std::string image: { "extra_absent.png", "extra_small.png", "extra_large.png" })
  {
    QtOpenQuestionDialog d(OpenQuestionFactory().Create(image + ",1+1=,2"));
    d.show();
    //Click on the image to show it full size
    for (QLabel * const label: d.findChildren<QLabel*>())
    {
      QMouseEvent e(QEvent::MouseButtonRelease, QPointF(1, 1), QPointF(1, 1), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
      QApplication::sendEvent(label, &e);
      WaitForDialogs();
    }
  }
  //Submit by clicking
  {
    QtOpenQuestionDialog d(OpenQuestionFactory().Create("-,1+1=,2"));
    d.SetAnswer("2");
    Click(d, "button_submit");
    assert(d.GetDialog().HasSubmitted());
  }
  {
    QtMultipleChoiceQuestionDialog d(MultipleChoiceQuestion("-,1+1=,2,3"));
    d.SelectOption(0);
    Click(d, "button_submit");
    assert(d.GetDialog().HasSubmitted());
  }
}

void TestQtMainDialog()
{
  assert(Throws([](){ delete CreateQtQuestionDialog(OtherQuestion()); }));
  const std::vector<std::shared_ptr<const Question>> questions = {
    OpenQuestionFactory().Create("-,1+1=,2").Clone()
  };
  //An exercise
  {
    QWidget parent;
    QtHometrainerMainDialog * const d = new QtHometrainerMainDialog(std::make_shared<HometrainerMainDialog>(questions), &parent);
    d->show();
    PressKey(*d, Qt::Key_A);
    assert(d->isVisible());
    dynamic_cast<QtOpenQuestionDialog*>(d->GetQuestionDialog())->SetAnswer("2");
    dynamic_cast<QtOpenQuestionDialog*>(d->GetQuestionDialog())->Submit();
    Click(*d, "button_next");
    PressKey(*d, Qt::Key_Escape);
    assert(!d->isVisible());
    d->show();
    Click(*d, "button_quit");
    assert(!d->isVisible());
  }
  //A visible test that is done, on the desktop and in a web browser
  for (const bool is_web_assembly: { false, true })
  {
    SetIsWebAssembly(is_web_assembly);
    HometrainerTestSession session;
    session.m_username = "Jane";
    session.m_key = 42;
    session.m_results_filename = "extra_jane.txt";
    QWidget parent;
    QtHometrainerMainDialog * const d = new QtHometrainerMainDialog(std::make_shared<HometrainerMainDialog>(questions, session), &parent);
    d->show();
    if (is_web_assembly) Cancel(); //Downloading the results
    dynamic_cast<QtOpenQuestionDialog*>(d->GetQuestionDialog())->SetAnswer("2");
    dynamic_cast<QtOpenQuestionDialog*>(d->GetQuestionDialog())->Submit();
    WaitForDialogs();
    assert(!d->isVisible());
  }
  SetIsWebAssembly(false);
}

void TestQtCreateDialogs()
{
  const std::string exercise = CreateExercise();
  CreateUnreadableFile();
  QDir().mkdir("extra_folder");

  //Create a test, on the desktop
  {
    QtHometrainerCreateTestDialog d;
    d.show();
    Cancel();
    Click(d, "button_load");
    SelectFile("extra_unreadable.txt");
    Click(d, "button_load");
    SelectFile(exercise);
    Click(d, "button_load");
    Click(d, "button_create");
    Cancel();
    Click(d, "button_save");
    SelectFile("extra_folder/test.txt");
    Click(d, "button_save");
    assert(IsRegularFile("extra_folder/test.txt"));
    //Saving fails, as the folder is absent
    SelectFile("extra_absent_folder/test.txt");
    Click(d, "button_save");
  }
  //Create a printable test, as a web page and as text
  {
    QtHometrainerCreatePrintableTestDialog d;
    d.show();
    SelectFile("extra_unreadable.txt");
    Click(d, "button_load");
    SelectFile(exercise);
    Click(d, "button_load");
    Click(d, "button_create");
    SelectFile("extra_folder/printable.html");
    Click(d, "button_save");
    assert(IsRegularFile("extra_folder/printable.html"));
    d.findChild<QComboBox*>("box_format")->setCurrentIndex(1);
    Click(d, "button_create");
    SelectFile("extra_folder/printable.txt");
    Click(d, "button_save");
    assert(IsRegularFile("extra_folder/printable.txt"));
  }
  //In a web browser, an example exercise can be selected or uploaded
  SetIsWebAssembly(true);
  {
    QtHometrainerCreateTestDialog d;
    d.show();
    EnterText(HometrainerResources().GetExerciseTest());
    Click(d, "button_load");
    EnterText("Upload an exercise from your computer...");
    SelectFile(exercise);
    Click(d, "button_load");
    //An uploaded file that cannot be saved locally, as there is a folder with that name
    QDir().mkpath("extra_upload");
    SaveContainer(HometrainerMenuDialog().GetExample(), "extra_upload/extra_folder");
    EnterText("Upload an exercise from your computer...");
    SelectFile("extra_upload/extra_folder");
    Click(d, "button_load");
    Click(d, "button_create");
    Cancel(); //Downloading the test
    Click(d, "button_save");
  }
  SetIsWebAssembly(false);
}

void TestQtScoreTestsDialog()
{
  const int key = 42;
  {
    HometrainerTestResults r("Alice");
    r.Add("--1+1=", true);
    SaveContainer(r.ToEncryptedLines(key), "extra_alice.txt");
  }
  {
    QtHometrainerScoreTestsDialog d;
    d.show();
    Cancel();
    Click(d, "button_select");
    SelectFile("extra_alice.txt");
    Click(d, "button_select");
    //Test results that are removed after selecting them
    d.SetFilenames( { "extra_absent.txt" } );
    d.SetSettings(key, 0);
    Click(d, "button_score");
    d.SetFilenames( { "extra_alice.txt" } );
    Click(d, "button_score");
    SelectFile("extra_folder/scores.csv");
    Click(d, "button_save");
    assert(IsRegularFile("extra_folder/scores_questions.csv"));
    //The questions cannot be saved, as there is a folder with that name
    QDir().mkdir("extra_folder/failing_questions.csv");
    SelectFile("extra_folder/failing.csv");
    Click(d, "button_save");
  }
  //In a web browser, results are uploaded one by one
  SetIsWebAssembly(true);
  {
    QtHometrainerScoreTestsDialog d;
    d.show();
    SelectFile("extra_alice.txt");
    Click(d, "button_select");
    SelectFile("extra_alice.txt");
    Click(d, "button_select");
    d.SetSettings(key, 0);
    Click(d, "button_score");
    Cancel(); //Downloading the student scores
    Cancel(); //Downloading the question scores
    Click(d, "button_save");
  }
  SetIsWebAssembly(false);
}

void TestQtMenuDialog()
{
  const std::string exercise = CreateExercise();
  SaveContainer( { GetHometrainerHeader() }, "extra_empty_exercise.txt");
  CreateUnreadableFile();
  SaveContainer(CreateTest(FileToVector(exercise), 2, 42), "extra_test.txt");
  SaveContainer( { Encranger(42).Encrypt(GetHometrainerHeader()) }, "extra_empty_test.txt");
  QDir().mkdir("extra_results");

  QtHometrainerMenuDialog d;
  d.show();
  Click(d, "button_about");
  Click(d, "button_create_test");
  Click(d, "button_create_printable_test");
  Click(d, "button_score_tests");

  //Create examples
  Cancel();
  Click(d, "button_create_examples");
  SelectFolder(QDir::current().absoluteFilePath("extra_results").toStdString());
  Click(d, "button_create_examples");
  //A folder that cannot be written to
  SelectFolder("/proc");
  Click(d, "button_create_examples");

  //Load an exercise
  SelectFile("extra_empty_exercise.txt");
  Click(d, "button_load_exercise");
  assert(!d.HasExercise());
  SelectFile("extra_unreadable.txt");
  Click(d, "button_load_exercise");
  SelectFile(exercise);
  Click(d, "button_load_exercise");
  assert(d.HasExercise());
  Click(d, "button_start_exercise");

  //Load a test
  SelectFile("extra_test.txt");
  EnterInt(41);
  Click(d, "button_load_test");
  assert(!d.HasTest());
  SelectFile("extra_empty_test.txt");
  EnterInt(42);
  Click(d, "button_load_test");
  assert(!d.HasTest());
  SelectFile("extra_test.txt");
  EnterInt(42);
  Click(d, "button_load_test");
  assert(d.HasTest());

  //Start a test: no name, no folder, a new file, an existing file
  EnterText(" ");
  Click(d, "button_start_test");
  EnterText("Jane");
  Cancel();
  Click(d, "button_start_test");
  EnterText("Jane");
  SelectFolder(QDir::current().absoluteFilePath("extra_results").toStdString());
  Click(d, "button_start_test");
  assert(IsRegularFile("extra_results/Jane.txt"));
  EnterText("Jane");
  SelectFolder(QDir::current().absoluteFilePath("extra_results").toStdString());
  ClickButton(QMessageBox::No);
  Click(d, "button_start_test");
  EnterText("Jane");
  SelectFolder(QDir::current().absoluteFilePath("extra_results").toStdString());
  ClickButton(QMessageBox::Yes);
  Click(d, "button_start_test");
  //A name that results in a file that cannot be created
  EnterText("absent_folder/Jane");
  SelectFolder(QDir::current().absoluteFilePath("extra_results").toStdString());
  Click(d, "button_start_test");

  //In a web browser
  SetIsWebAssembly(true);
  {
    QtHometrainerMenuDialog e;
    e.show();
    e.LoadTest("extra_test.txt", 42);
    EnterText("Joe");
    Click(e, "button_start_test");
    assert(IsRegularFile("Joe.txt"));
  }
  SetIsWebAssembly(false);

  Click(d, "button_quit");
  assert(!d.isVisible());
}

} //~namespace

void ribi::TestHometrainerExtra()
{
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, HandleDialogs);
  timer.start(50);

  TestHelper();
  TestQuestions();
  TestMainDialog();
  TestMenuDialog();
  TestQtQuestionDialogs();
  TestQtMainDialog();
  TestQtCreateDialogs();
  TestQtScoreTestsDialog();
  TestQtMenuDialog();
}

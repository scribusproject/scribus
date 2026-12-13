
#include <QTest>
//#include "testGlyphStore.h"
//#include "testIndex.h"
#include "scconfig.h"
#ifdef HAVE_LIBZIP
#include "testScZipHandler.h"
#endif
#include "testStoryText.h"
#include "runtests.h"

int RunTests::runTests(int argc, char ** argv)
{ 
	QList<QObject *> testObjects;
//	testObjects << new TestGlyphStore();
#ifdef HAVE_LIBZIP
	testObjects << new TestScZipHandler();
#endif
	testObjects << new TestStoryText();
//	testObjects << new TestIndex();
	int failed = 0;
	for (int i = 0; i < testObjects.count(); ++i)
	{
		int rc = QTest::qExec(testObjects[i], argc, argv);
		if (rc != 0)
		{
			qDebug() << "          <<<<<<<<<< FAIL!" << rc << ">>>>>>>>>";
			++failed;
		}
	}
	return failed;
}

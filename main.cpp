#include <QCoreApplication>
#include "imgur.h"

void uploadProgress(double perc);
void imageUrl(QString url);
void deleteHash(QString url);
void errorMessage(QString err);

int main(int argc, char *argv[]) {

	bool forgetAccount = false;
	bool anonymousUpload = false;
	QString uploadFile = "/home/luspi/Programming/imgur/imgurtest.jpg";
	QString localAccountData = QDir::homePath() + "/.config/ImgurQt/user";

	if(argc == 1 || (argc == 2 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help"))) {
		std::cout << R"d(
 Qt-based imgur.com uploader, API version 3

 Usage: imgur [options] <filename>

 Options:
   --forget            Forget previously connected account
   --anonymous         Upload image anonymusly, without connecting to account
   --local <filename>  Specifies local file for storing user data (default: ~/.config/ImgurQt/user)
   -h, --help          Display this help message
)d"
				  << std::endl;

		return 0;
	}

	QCoreApplication a(argc, argv);

	ShareOnline::Imgur imgur(localAccountData);

	if(forgetAccount)
		imgur.forgetAccount();

	if(!anonymousUpload) {
		if(!imgur.connectAccount()) {
			QString web = imgur.authorizeUrlForPin();
			std::cout << "Go to this website to obtain a PIN code: " << web.toStdString() << std::endl;
			imgur.authorizeHandlePin();
		}
		imgur.upload("/home/luspi/Programming/imgur/imgurtest.jpg");
	} else
		imgur.anonymousUpload("/home/luspi/Programming/imgur/imgurtest.jpg");

	QObject::connect(&imgur, &ShareOnline::Imgur::imgurUploadProgress, &uploadProgress);
	QObject::connect(&imgur, &ShareOnline::Imgur::imgurImageUrl, &imageUrl);
	QObject::connect(&imgur, &ShareOnline::Imgur::imgurDeleteHash, &deleteHash);
	QObject::connect(&imgur, &ShareOnline::Imgur::errorOccured, &errorMessage);
	QObject::connect(&imgur, &ShareOnline::Imgur::abortAllRequests, qApp, &QCoreApplication::quit);
	QObject::connect(&imgur, &ShareOnline::Imgur::finished, qApp, &QCoreApplication::quit);

	return a.exec();
}

void uploadProgress(double perc) {
	std::cout << "Upload " << (int)(100*perc) << "% completed" << std::endl;
}
void imageUrl(QString url) {
	if(url == "")
		std::cout << "Operation aborted..." << std::endl;
	else
		std::cout << "Image URL: " << url.toStdString() << std::endl;
}
void deleteHash(QString url) {
	if(url == "")
		std::cout << "Operation aborted..." << std::endl;
	else
		std::cout << "Delete URL: http://imgur.com/delete/" << url.toStdString() << std::endl;
}
void errorMessage(QString err) {
	std::cout << "Error encountered: " << std::endl << err.toStdString() << std::endl;
}

#include <QCoreApplication>
#include <iostream>
#include "imgur.h"

void uploadProgress(double perc);
void imageUrl(QString url);
void deleteHash(QString url);
void errorMessage(QString err);
void sayGoodbye();

int main(int argc, char *argv[]) {

	// Some options
	bool connectAccount = false;
	bool forgetAccount = false;
	bool anonymousUpload = false;
	QString uploadFile = "";
	QString delHash = "";
	QString localAccountData = QDir::homePath() + "/.config/ImgurQt/user";

	// If no option/filename specified, or if help requested, display help message
	if(argc == 1 || (argc == 2 && (std::string(argv[1]) == "-h" || std::string(argv[1]) == "--help"))) {
		std::cout << R"d(
 Qt-based imgur.com uploader, using imgur.com API version 3.

 Usage: imgur [options] <filename>

 Options:
   --connect           Authenticate with an imgur.com user account and terminate
   --forget            Forget previously connected account and terminate
   --anonymous         Upload image anonymusly, without connecting to account
   --local <filename>  Specifies local file for storing user data (default: ~/.config/ImgurQt/user)
   --delete <delete_hash> Delete
   -h, --help          Display this help message"
)d"
				  << std::endl;

		// After displaying the help message, we do nothing else and quit
		return 0;

	}

	// Parse all command line options
	for(int i = 1; i < argc; ++i) {

		if(std::string(argv[i]) == "--connect")
			connectAccount = true;
		else if(std::string(argv[i]) == "--forget")
			forgetAccount = true;
		else if(std::string(argv[i]) == "--anonymous")
			anonymousUpload = true;
		else if(std::string(argv[i]) == "--local" && argc > i+1)
			localAccountData = QString(argv[i+1]);
		else if(std::string(argv[i]) == "--delete" && argc > i+1)
			delHash = QString(argv[i+1]);
		else
			uploadFile = QString(argv[i]);

	}

	// Create some space, display an empty line
	std::cout << std::endl;

	// Intialise the application instance
	QCoreApplication a(argc, argv);

	// Set up an ImgurQt instance
	ShareOnline::Imgur imgur(localAccountData);

	// Some signal/slot connections
	QObject::connect(&imgur, &ShareOnline::Imgur::imgurUploadProgress, &uploadProgress);
	QObject::connect(&imgur, &ShareOnline::Imgur::imgurImageUrl, &imageUrl);
	QObject::connect(&imgur, &ShareOnline::Imgur::imgurDeleteHash, &deleteHash);
	QObject::connect(&imgur, &ShareOnline::Imgur::errorOccured, &errorMessage);
	QObject::connect(&imgur, &ShareOnline::Imgur::abortAllRequests, qApp, &QCoreApplication::quit);
	QObject::connect(&imgur, &ShareOnline::Imgur::finished, qApp, &QCoreApplication::quit);
	QObject::connect(qApp, &QCoreApplication::aboutToQuit, &sayGoodbye);

	// Connect to an account
	if(connectAccount) {

		// What is going on
		std::cout << "Authenticating with an imgur.com user account..." << std::endl;

		// Obtain authorisation URL
		QString web = imgur.authorizeUrlForPin();
		std::cout << "Go to this website to obtain a PIN code: " << web.toStdString() << std::endl;

		// Ask user to enter the PIN they obtained
		std::string pin;
		std::cout << "Enter here the PIN you obtain: ";
		std::cin >> pin;

		// Handle PIN provided by user
		imgur.authorizeHandlePin(QByteArray::fromStdString(pin));

		// Quit as soon as event handling is available
		QTimer::singleShot(0,qApp, SLOT(quit()));

		// Don't go any further
		return a.exec();

	}

	// Forget any authenticated account
	if(forgetAccount) {

		// What is going on
		std::cout << "Forgetting authentication to imgur.com user account... ";

		// Forget user account
		imgur.forgetAccount();

		// And say done, just for fun
		std::cout << "Done!" << std::endl;

		// Quit as soon as event handling is available
		QTimer::singleShot(0,qApp, SLOT(quit()));

		// Don't go any further
		return a.exec();

	}

	// Check whether the uploadFile is a valid filename
	if(!QFileInfo(uploadFile).exists()) {

		// Display error message
		std::cout << "ERROR! The specified image with filename '" << uploadFile.toStdString() << "' doesn't seem to exist... Quitting now!" << std::endl;

		// Quit as soon as event handling is available
		QTimer::singleShot(0,qApp, SLOT(quit()));

		// Don't go any further
		return a.exec();

	}

	// If we have an upload file...
	if(uploadFile != "") {

		// NOT an anonymous upload, i.e., a authentication with an imgur.com user account is required
		if(!anonymousUpload) {

			// Tell the user what ImgurQt is going to do
			std::cout << "Starting upload of file '" << QFileInfo(uploadFile).fileName().toStdString() << "'" << std::endl << std::endl;

			// If no existing authentication to a user account is available
			if(!imgur.connectAccount()) {

				// Obtain authorisation URL
				QString web = imgur.authorizeUrlForPin();
				std::cout << "Go to this website to obtain a PIN code: " << web.toStdString() << std::endl;

				// Ask user to enter the PIN they obtained
				std::string pin;
				std::cout << "Enter here the PIN you obtain: ";
				std::cin >> pin;

				// Handle PIN provided by user
				imgur.authorizeHandlePin(QByteArray::fromStdString(pin));

			}

			// Upload image file
			imgur.upload(uploadFile);

		// Anonymously upload image to imgur.com
		} else {

			// Tell the user what ImgurQt is going to do
			std::cout << "Doing an anonymous upload of file '" << QFileInfo(uploadFile).fileName().toStdString() << "'" << std::endl << std::endl;

			// Upload image file
			imgur.anonymousUpload(uploadFile);

		}

	// If we don't have an upload file, then what has been passed on should be a deleteHash
	} else if(delHash != "")
		imgur.deleteImage(delHash);

	// Arrived at the end of the main() function
	return a.exec();

}

// Display upload progress
void uploadProgress(double perc) {
	int percentage = (int)(100*perc);
	std::cout << "Upload " << percentage << "% completed" << std::endl;
	if(percentage == 100) std::cout << std::endl;
}

// Display image URL (if empty, then operation was aborted)
void imageUrl(QString url) {
	if(url == "")
		std::cout << "Operation aborted..." << std::endl;
	else
		std::cout << "Image URL: " << url.toStdString() << std::endl;
}

// Display image deletion hash (if empty, then operation was aborted)
void deleteHash(QString url) {
	if(url == "")
		std::cout << "Operation aborted..." << std::endl;
	else
		std::cout << "Delete Hash: " << url.toStdString() << " (Either pass it back to ImgurQt using the '--delete' flag or go to 'http://imgur.com/delete/" << url.toStdString() << ")" << std::endl;
}

// Display an error message that has occured
void errorMessage(QString err) {
	std::cout << "Error encountered: " << std::endl << err.toStdString() << std::endl;
}

// At the end, we politely say goodbye
void sayGoodbye() {
	std::cout << std::endl << "Goodbye!" << std::endl << std::endl;
}

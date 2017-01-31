#include "imgur.h"

ShareOnline::Imgur::Imgur(QString localConfigFile, QObject *parent) : QObject(parent) {

	// set up network access manager, used in various locations below
	networkManager = new QNetworkAccessManager;

	// Initialise client config to empty strings
	imgurClientID = "";
	imgurClientSecret = "";

	// Initialise user config to empty strings
	access_token = "";
	refresh_token = "";

	// Location of local file containing acces_/refresh_token
	imgurLocalConfigFilename = localConfigFile;

	// This ensures the path actually exists
	QFileInfo info(localConfigFile);
	QDir dir;
	dir.mkpath(info.absolutePath());

	// An encryption handler to encrypt sensitive user data
	crypt = SimpleCrypt((qint64)SIMPLECRYPTKEY);

	// An error will lead to an abort
	connect(this, &ShareOnline::Imgur::errorOccured, this, &ShareOnline::Imgur::abort);

}

// Return the web address to obtain a new pin
QString ShareOnline::Imgur::authorizeUrlForPin() {

	// Any error is handled by this function
	if(!requestClientIdSecretFromServer())
		return "";

	// return authorisation url
	return QString("https://api.imgur.com/oauth2/authorize?client_id=%1&response_type=pin&state=requestaccess").arg(imgurClientID);

}

// Handle a new PIN (either passed on or request via cin)
bool ShareOnline::Imgur::authorizeHandlePin(QByteArray pin) {

	// Read client id and secret from server
	if(!requestClientIdSecretFromServer())
		return false;

	// If no PIN, request pin via cin from user
	if(pin == "") {
		std::cout << "Enter here the PIN you obtain: ";
		std::string cin_pin;
		std::cin >> cin_pin;
		pin = QByteArray::fromStdString(cin_pin);
	}

	// Compose data to send as post message
	QByteArray postData;
	postData.append("client_id=");
	postData.append(imgurClientID);
	postData.append("&client_secret=");
	postData.append(imgurClientSecret);
	postData.append("&grant_type=pin&pin=");
	postData.append(pin);

	// Send network request
	QNetworkRequest req(QUrl(QString("https://api.imgur.com/oauth2/token.xml")));
	req.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
	QNetworkReply *reply = networkManager->post(req, postData);

	// Synchronous connect
	QEventLoop loop;
	connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
	loop.exec();

	// Read reply
	QString resp = reply->readAll();

	// Reset variables
	access_token = "";
	refresh_token = "";

	// If not successful
	if(resp.contains("success=\\\"0\\\"")) {
		QString status = resp.split("status=\\\"").at(1).split("\\\"").at(0);
		QString errorMsg = resp.split("<error>").at(1).split("</error>").at(0);
		std::stringstream ss;
		ss << "ERROR: Status: " << status.toInt() << " - Error message: " << errorMsg.toStdString();
		std::cout << ss.str() << std::endl;
		emit errorOccured(QString::fromStdString(ss.str()));
		return false;
	}

	// Read access_token
	if(resp.contains("<access_token>"))
		access_token = resp.split("<access_token>").at(1).split("</access_token>").at(0);
	else {
		QString ret = "ERROR! No access_token as part of response... Unable to proceed!";
		std::cout << ret.toStdString() << std::endl;
		emit errorOccured(ret);
		return false;
	}
	// Read refresh_token
	if(resp.contains("<refresh_token>"))
		refresh_token = resp.split("<refresh_token>").at(1).split("</refresh_token>").at(0);

	// Save data to file
	return saveAccessRefreshToken(imgurLocalConfigFilename);

}

// Save access stuff to file
bool ShareOnline::Imgur::saveAccessRefreshToken(QString filename) {

	// If no filename passed on, ask for filename from user via cin
	if(filename == "") {
		std::cout << "Enter a filename: ";
		std::string fn;
		std::cin >> fn;
		filename = QString::fromStdString(fn);
	}

	// Compose text file content
	QString txt = QString("%1\n%2\n").arg(access_token).arg(refresh_token);

	// Initiate and open file
	QFile file(filename);
	if(!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		QString ret = "ERROR: Unable to write access_token and refresh_token to file...";
		std::cout << ret.toStdString() << std::endl;
		emit errorOccured(ret);
		return false;
	}


	// Write encrypted data to file
	QTextStream out(&file);
	out << crypt.encryptToString(txt);

	// Close file
	file.close();

	// And successfully finished
	return true;

}

// Read client id and secret from server
bool ShareOnline::Imgur::requestClientIdSecretFromServer() {

	// If we have done it already, no need to do it again
	if(imgurClientID != "" && imgurClientSecret != "")
		return true;

	// Request text file from server
	QNetworkRequest req(QUrl("http://photoqt.org/oauth2/imgur.php"));
	req.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
	QNetworkReply *reply = networkManager->get(req);

	// Synchronous connect
	QEventLoop loop;
	connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
	loop.exec();

	// Read reply data
	QString dat = reply->readAll();
	reply->deleteLater();

	// If response invalid
	if(!dat.contains("client_id=") || !dat.contains("client_secret=")) {
		std::stringstream ss;
		ss << "ERROR: Unable to obtain client_id/client_secret from server! Reply data invalid: " << dat.toStdString();
		std::cout << ss.str() << std::endl;
		emit errorOccured(QString::fromStdString(ss.str()));
		emit abortAllRequests();
		return false;
	}

	// Split client id and secret out of reply data
	imgurClientID = dat.split("client_id=").at(1).split("\n").at(0).trimmed();
	imgurClientSecret = dat.split("client_secret=").at(1).split("\n").at(0).trimmed();

	return true;

}

// Forget the currently connected account
bool ShareOnline::Imgur::forgetAccount() {

	// Delete file
	QFile file(imgurLocalConfigFilename);
	if(file.exists() && !file.remove()) {
		std::stringstream ss;
		ss << "ERROR: Can't forget previous account. File deletion failed with error message: " << file.errorString().trimmed().toStdString();
		std::cout << ss.str() << std::endl;
		emit errorOccured(QString::fromStdString(ss.str()));
		return false;
	}

	// Make sure the file is gone
	int counter = 0;
	while(file.exists() && counter < 100) {
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
		++counter;
	}

	// Successfully forgot about account
	return true;

}

// Connect to saved account and return success
bool ShareOnline::Imgur::connectAccount() {

	// If data is stored
	if(QFile(imgurLocalConfigFilename).exists()) {

		// reset access/refresh tokens
		access_token = "";
		refresh_token = "";

		// Initiate and open config file
		QFile file(imgurLocalConfigFilename);
		if(!file.open(QIODevice::ReadOnly)) {
			QString ret = "ERROR: Unable to read saved access_token... Requesting new one!";
			std::cout << ret.toStdString() << std::endl;
			emit errorOccured(ret);
			return false;
		}

		// Read contents of file
		QString cont = "";
		QTextStream in(&file);
		cont = crypt.decryptToString(in.readAll());

		// Check for general file format
		if(!cont.contains("\n")) {
			QString ret = "ERROR: invalid file format.";
			std::cout << ret.toStdString() << std::endl;
			emit errorOccured(ret);
			return false;
		}

		// Obtain user config
		access_token = cont.split("\n").at(0);
		refresh_token = cont.split("\n").at(1).split("\n").at(0);

		// Close file and report success
		file.close();

		// Yay!! Success!!
		return true;
	}

	// No stored config data found
	return false;

}

// Upload a file to a connected account
void ShareOnline::Imgur::upload(QString filename) {

	// Ensure an access token is set
	if(access_token == "") {
		QString ret = "ERROR! Unable to upload image, no access_token set... Did you connect to an account?";
		std::cout << ret.toStdString() << std::endl;
		emit errorOccured(ret);
		return;
	}

	// Ensure that filename is not empty and that the file exists
	if(filename.trimmed() == "" || !QFileInfo(filename).exists()) {
		std::stringstream ss;
		ss << "ERROR! Filename '" << filename.toStdString() << "' for uploading to imgur.com is invalid";
		std::cout << ss.str() << std::endl;
		emit errorOccured(QString::fromStdString(ss.str()));
		return;
	}

	// Initiate file and open for reading
	QFile file(filename);
	if(!file.open(QIODevice::ReadOnly)) {
		std::stringstream ss;
		ss << "ERROR! Can't open file '" << filename.toStdString() << "' for reading to upload to imgur.com";
		std::cout << ss.str() << std::endl;
		emit errorOccured(QString::fromStdString(ss.str()));
		return;
	}

	// Read binary data of file to bytearray
	QByteArray byteArray = file.readAll();
	file.close();

	// Setup network request, use XML format
	QNetworkRequest req(QUrl("https://api.imgur.com/3/image.xml"));
	// the following is not necessary (it's the default), but avoids an error message on std::cout
	req.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
	// Set access_token to prove authorisation to connect to account
	req.setRawHeader("Authorization", QByteArray("Bearer ") + access_token.toLatin1());

	// Send upload request and connect to feedback signals
	QNetworkReply *reply = networkManager->post(req, byteArray);
	connect(reply, &QNetworkReply::finished, this, &ShareOnline::Imgur::uploadFinished);
	connect(reply, &QNetworkReply::uploadProgress, this, &ShareOnline::Imgur::uploadProgress);
	// The following has to use the old syntax, as there is also a accessor member (not a signal) to access the error with the same name
	connect(reply, SIGNAL(error(QNetworkReply::NetworkError)), this, SLOT(uploadError(QNetworkReply::NetworkError)));
	connect(this, &ShareOnline::Imgur::abortAllRequests, reply, &QNetworkReply::abort);

	// Phew, no error occured!

}

void ShareOnline::Imgur::anonymousUpload(QString filename) {

	// Read client id and secret from server
	if(!requestClientIdSecretFromServer())
		return;

	// Ensure that filename is not empty and that the file exists
	if(filename.trimmed() == "" || !QFileInfo(filename).exists()) {
		std::stringstream ss;
		ss << "ERROR! Filename '" << filename.toStdString() << "' for uploading to imgur.com is invalid";
		std::cout << ss.str() << std::endl;
		emit errorOccured(QString::fromStdString(ss.str()));
		return;
	}

	// Initiate file and open for reading
	QFile file(filename);
	if(!file.open(QIODevice::ReadOnly)) {
		std::stringstream ss;
		ss << "ERROR! Can't open file '" << filename.toStdString() << "' for reading to upload to imgur.com";
		std::cout << ss.str() << std::endl;
		emit errorOccured(QString::fromStdString(ss.str()));
		return;
	}

	// Read binary data of file to bytearray
	QByteArray byteArray = file.readAll();

	// Setup network request (XML format)
	QNetworkRequest request(QUrl("https://api.imgur.com/3/image.xml"));
	request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
	request.setRawHeader("Authorization", QString("Client-ID " + imgurClientID).toLatin1());

	// Send upload request and connect to feedback signals
	QNetworkReply *reply = networkManager->post(request, byteArray);
	connect(reply, &QNetworkReply::finished, this, &ShareOnline::Imgur::uploadFinished);
	connect(reply, &QNetworkReply::uploadProgress, this, &ShareOnline::Imgur::uploadProgress);
	connect(reply, SIGNAL(error(QNetworkReply::NetworkError)), this, SLOT(uploadError(QNetworkReply::NetworkError)));
	connect(this, &ShareOnline::Imgur::abortAllRequests, reply, &QNetworkReply::abort);

	// Phew, no error occured!

}

// Handle upload progress
void ShareOnline::Imgur::uploadProgress(qint64 bytesSent, qint64 bytesTotal) {

	// Avoid division by zero
	if(bytesTotal == 0)
		return;

	// Compute and emit progress, between 0 and 1
	double progress = (double)bytesSent/(double)bytesTotal;
	emit imgurUploadProgress(progress);

}

// An error occured
void ShareOnline::Imgur::uploadError(QNetworkReply::NetworkError err) {

	// Access sender object and delete it
	QNetworkReply *reply = (QNetworkReply*)(sender());
	reply->deleteLater();

	// This is an error, but caused by the user (by calling abort())
	if(err == QNetworkReply::OperationCanceledError)
		return;

	// Compose, output, and emit error message
	QString ret = "ERROR! An error occured while uploading image: " + err;
	std::cout << ret.toStdString() << std::endl;
	emit errorOccured(ret);

}

// Finished uploading an image
void ShareOnline::Imgur::uploadFinished() {

	// The sending network reply
	QNetworkReply *reply = (QNetworkReply*)(sender());

	// The reply is not open when operation was aborted
	if(!reply->isOpen()) {
		emit imgurImageUrl("");
		return;
	}

	// Read output from finished network reply
	QString resp = reply->readAll();

	// Delete sender object
	reply->deleteLater();

	// If there has been an error...
	if(resp.contains("success=\\\"0\\\"")) {
		QString errorMsg = resp.split("<error>").at(1).split("</error>").at(0);
		QString ret = "ERROR! An error occured. Error message: " + errorMsg;
		std::cout << ret.toStdString() << std::endl;
		emit errorOccured(ret);
		return;
	}

	// If data doesn't contain a valid link, something went wrong
	if(!resp.contains("<link>") || !resp.contains("<deletehash>")) {
		QString ret = "ERROR! Invalid return data received: " + resp;
		std::cout << ret.toStdString() << std::endl;
		emit errorOccured(ret);
		return;
	}

	// Read out the link
	QString imgLink = resp.split("<link>").at(1).split("</link>").at(0);
	QString delHash = resp.split("<deletehash>").at(1).split("</deletehash>").at(0);
	// and tell the user
	emit imgurImageUrl(imgLink);
	emit imgurDeleteHash(delHash);
	emit finished();

}

// Abort all network requests and stop
void ShareOnline::Imgur::abort() {
	// We do it twice spaced out, in case we were just before a networkrequest to really cancel everything
	emit abortAllRequests();
	QTimer::singleShot(500, this, &ShareOnline::Imgur::abortAllRequests);
}

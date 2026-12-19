// QtFugue - TinyFugue's engine with a Qt user interface
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslKey>
#include <QSslServer>

// a self-signed certificate for 127.0.0.1, for a TLS server in the test
inline const char TestCertificate[] =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIDHDCCAgSgAwIBAgIUa07XEU1ZsRN9K1Z8x9dLrInQVHUwDQYJKoZIhvcNAQEL\n"
    "BQAwFDESMBAGA1UEAwwJMTI3LjAuMC4xMCAXDTI2MTIxODAzMzAxN1oYDzIxMjYx\n"
    "MTI0MDMzMDE3WjAUMRIwEAYDVQQDDAkxMjcuMC4wLjEwggEiMA0GCSqGSIb3DQEB\n"
    "AQUAA4IBDwAwggEKAoIBAQDXIMYxzUclgPStr3St5kb6FeGQfE0VClZHjWXsPlTG\n"
    "Klc4g9bm5A4IwjluR/B32/L0pNNBNeBGXJLncMNVqnf5DBbLWUXBh02mGKanDXrN\n"
    "29UtHRB0/N1+iuL9EL2Gafo2PPcKYP49/UUiNeY6KKZVPp93JxEVmdzTWqLAHHv8\n"
    "J4E23P10Ew+etTaMqShUSxBxkABGMdHvyJKrZqMFRGdkYuau04sYeQmASiVk6K+b\n"
    "RpJTwvdDPcBMum83V9bOnCijwovT9W2mbWyXhJLPNmlHocFfFr76cK2mSSKWoLP/\n"
    "XExT4A1g3FMiRWYRxXQ5cPLLfC/z6GLDH9q/Bq5uMXSXAgMBAAGjZDBiMB0GA1Ud\n"
    "DgQWBBStZS0qrqT+CrFKJJMNEocKFhJFaDAfBgNVHSMEGDAWgBStZS0qrqT+CrFK\n"
    "JJMNEocKFhJFaDAPBgNVHRMBAf8EBTADAQH/MA8GA1UdEQQIMAaHBH8AAAEwDQYJ\n"
    "KoZIhvcNAQELBQADggEBAJr7edNFtHwlt8VTYnykYWhtGGAnJlQYYf2j2Tsmv/lv\n"
    "lVKYPhupkVt0TvdWgQx83OOpu/7Kt9V/qEQr3qlBPfvWlFIXzl2UQ8ue0xc7Ebng\n"
    "1veZoTyRVGrd7HeMU8xAyCY4vycXC+G9eQYQxqmRQx6W5Mqtmwg2lgQQuKR2aHOa\n"
    "wSpxeXBh53NpwKdTZuUpgil+yv3gEvzAr35V+lby6nWUL4Ld/9El9tVa1xtJJFP2\n"
    "9bMvUp6vw25zHK5D7cTRXtKiTZVgoqofUMU6xOVAfxYGImkSnbOHPKEFP5XL2jsa\n"
    "85Ry1NfFXXQ/CfaAilHAa5QdjILm92ZrYW8rlBDuC8g=\n"
    "-----END CERTIFICATE-----\n";
inline const char TestKey[] =
    "-----BEGIN PRIVATE KEY-----\n"
    "MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQDXIMYxzUclgPSt\n"
    "r3St5kb6FeGQfE0VClZHjWXsPlTGKlc4g9bm5A4IwjluR/B32/L0pNNBNeBGXJLn\n"
    "cMNVqnf5DBbLWUXBh02mGKanDXrN29UtHRB0/N1+iuL9EL2Gafo2PPcKYP49/UUi\n"
    "NeY6KKZVPp93JxEVmdzTWqLAHHv8J4E23P10Ew+etTaMqShUSxBxkABGMdHvyJKr\n"
    "ZqMFRGdkYuau04sYeQmASiVk6K+bRpJTwvdDPcBMum83V9bOnCijwovT9W2mbWyX\n"
    "hJLPNmlHocFfFr76cK2mSSKWoLP/XExT4A1g3FMiRWYRxXQ5cPLLfC/z6GLDH9q/\n"
    "Bq5uMXSXAgMBAAECggEAIrfC1Im06CwKELempGPr43NBjlBJHlKnPu/mWXxrsPln\n"
    "TxMTzPpT+3zgyNfqSmWgLXQmNblsot5QxPIRTBNxPiuByDp1g/iCgwIqbv5BadSG\n"
    "8DtnCwI9+qyOWlnnxDf5LeSj17R0g2uKyy0YpR0nTs2G7bNL0gkdNqzDZC6Uocow\n"
    "lGbp89imfmU0t0rbAD/C08ozy0mnUveiIynuBa7WvoI4h8irEP9PfvKuo3eqETRv\n"
    "sSE/jia1sGSSjS/5ra+3pXwpKD4m8AJ9JQtPuS94TfNozWIOmJfDOvq2M0qT6JFb\n"
    "k6eyo+dTqiK3+N+mX5pcrWhPeCZsOiEvM7NZBoQ9TQKBgQDsBCrB7ZwUm7JydRDY\n"
    "T3q9z21cMm7sVzz5YcBg+1XB1mbkSY67jvT0lc9t8ZuMyXsXBn/Y9GL+E2/v0ny0\n"
    "UIRPm2ENDfCTzTKIlQ7T9rM2J/SqXm3//1SAK06JCpyMNGCozRoNmvd7bQvzFqCC\n"
    "dUzQE5Qyz9cmC6ZbasJOGXRNbQKBgQDpV9adlXsyLEZaykJwjBlbu6iJ7KLGTvn4\n"
    "IFGGdmV7IK1hN4239Tehsh1YYhi7cd81/YWE7QZzrWgBH9X+l9yJ16x6RhcSmrxL\n"
    "/eX//hXhPdFatTeBWjOG+7Az3QKdFbuBUzYCyLbswTVhUlByOdrDwdeti4U6hmCx\n"
    "FaLwLqibkwKBgQDWvIPapkHYTkDx+qk05jua71tlA04BIu6LR/EtTAAeuOAs3PBM\n"
    "nikpUBTGx4jrc3XW4Ub5MoHPAghaf3yO4qM/evO2WPSGxbAwrM4s9MzhfUESsZAL\n"
    "11getUhjT5BX0GARtWr67gA2AGVa6z9m8yrMNsQj5w6twvO9QUlAndA/kQKBgG/H\n"
    "/2zAJiMz6IQnrkpCIwe5zxQ7gwKi5MaDnOpgH18rmUMgHMjKNNtF+x7S52wsMbSo\n"
    "fWTfMx8JK/CV8qqizyhNZDezCeyEqb1xpNPMQWkEdx0QAMX7kwGP4qoFrvHXblqW\n"
    "pSISSucB63NyvkzqAC2U16AwXSNbKkjKx6Jth6H3AoGAKBUyLon3z3nOqqqoLPkz\n"
    "uhNm2zliPl5WGPXfUzuiPZdDJR2zX2Wqhiid0ptFTq05CS0ZPp6hieGeA5GQB48k\n"
    "i5JIqp/a3ITCOZHHa+wOlLB8OXAXfubMnLj73CQzWyf5wIhVDDu9nj8IU0kztqGH\n"
    "5cDXUIUfCVkmfplUmFWWY4U=\n"
    "-----END PRIVATE KEY-----\n";

// a server with it, on this computer
inline bool listenWithTestCertificate(QSslServer *server)
{
    QSslConfiguration conf = QSslConfiguration::defaultConfiguration();
    conf.setLocalCertificate(QSslCertificate(QByteArray(TestCertificate)));
    conf.setPrivateKey(QSslKey(QByteArray(TestKey), QSsl::Rsa));
    server->setSslConfiguration(conf);
    return server->listen(QHostAddress::LocalHost);
}

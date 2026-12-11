# Ozora Mail

A small mail client written in C++ on the Ozora 2D framework (SDL3), with the look of the Ozora game menus and site.

> **Ozora Mail is made for internal use at Ozora. It is not a public service, and no mail service is offered to
> anyone outside Ozora. You are welcome to use the source to implement your own.**

## Screenshots

Taken with the built-in demo data, so none of this is real mail.

| Sign in | Inbox | Group mailbox |
|---|---|---|
| ![Sign in](docs/0-login.png) | ![Inbox](docs/1-inbox.png) | ![Group mailbox](docs/2-group.png) |

| Archive | Spam | Reading |
|---|---|---|
| ![Archive](docs/3-archive.png) | ![Spam](docs/4-spam.png) | ![Thread](docs/6-thread.png) |

| Compose |
|---|
| ![Compose](docs/7-compose.png) |

## What it does

* **Mailboxes:** a personal mailbox plus any number of shared group mailboxes (support@, studio@, ...). They are all
  signed in at the same time and you switch between them from the top strip.
* **Folders:** Inbox, Archive, Spam and Sent.
* **Reading:** HTML mail is turned into clean text. Style and script blocks are dropped and very long mails are cut off,
  so big newsletters stay fast.
* **Attachments:** each one has a SAVE button.
* **Compose and reply:** pick which mailbox to send from, with To, CC, subject and body.
* **Accounts screen:** switch the personal account, add or remove group mailboxes.

## How it works

* The UI only reads an in-memory cache and never touches the network. Each mailbox has its own background worker.
* Mail is read over IMAP (implicit TLS) and sent over SMTP submission (STARTTLS). The app uses the standard IMAP/SMTP
  protocols, nothing server-specific.
* TLS certificates are always verified against the server's host name (mbedTLS). There is no option to turn this off.
* Messages are tracked by IMAP UID and UIDVALIDITY. The app never touches the server's mail files directly.
* Archive moves a message to the Archive folder and Spam moves it to Junk. Deleting from Spam removes it for good.
  Missing Archive, Junk and Sent folders are created on first connect.
* After a message is sent, a copy is saved to Sent, because the server does not do it.
* Mail actions apply on screen first and the server follows. Archive and Spam offer an UNDO.

## Layout

```
app/src/main/cpp/
  ui/        painter, look (menu style), input, text editing
  screens/   mailbox, thread, compose, login, accounts
  backend/   MailBackend interface, ImapBackend (real server), MockBackend (demo data)
  mail/      IMAP, SMTP, MIME parsing
  net/       TLS connection
  core/      saved accounts, downloads, small helpers
tools/       a small fake mail server for local testing
```

The UI talks to the `MailBackend` interface only, so another backend can be plugged in without touching the screens.

## Security notes

* Saved passwords are stored as plain text in the app's private folder. Moving them to the Android Keystore is still to do.
* Android app backup is turned off for that reason.
* Downloaded attachments are saved as they arrive and are not scanned.

## Status

Working and used internally. It has been exercised against a local test server; the Android build is the least tested part.

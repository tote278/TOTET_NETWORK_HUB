import hashlib
import secrets
import time

SESSION_SECONDS = 1800
ROUNDS = 120_000


def text_size(value):
    if not isinstance(value, str) or "\x00" in value:
        return -1
    try:
        return len(value.encode("utf-8"))
    except UnicodeEncodeError:
        return -1


def valid_password(password):
    return 12 <= text_size(password) <= 64


def new_credentials(password):
    salt = secrets.token_hex(16)
    return {"salt": salt, "digest": derive(password, salt)}


def derive(password, salt):
    return hashlib.pbkdf2_hmac("sha256", password.encode("utf-8"),
                               bytes.fromhex(salt), ROUNDS).hex()


class Sessions:
    def __init__(self):
        self.token = None
        self.csrf = None
        self.expiry = 0
        self.failures = 0
        self.retry_at = 0

    def allowed(self):
        if self.retry_at and time.monotonic() >= self.retry_at:
            self.retry_at = 0
            self.failures = 0
        return not self.retry_at

    def failed(self):
        self.failures += 1
        if self.failures == 5:
            self.retry_at = time.monotonic() + 60

    def open(self):
        self.token = secrets.token_hex(32)
        self.csrf = secrets.token_hex(24)
        self.expiry = time.monotonic() + SESSION_SECONDS
        self.retry_at = self.failures = 0
        return self.token, self.csrf

    def valid(self, token):
        return (self.token is not None and token is not None and token.isascii()
                and time.monotonic() < self.expiry and secrets.compare_digest(token, self.token))

    def close(self):
        self.token = self.csrf = None


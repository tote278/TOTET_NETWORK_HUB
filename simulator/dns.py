import re
from collections import OrderedDict


def normalize(domain):
    if not isinstance(domain, str) or not domain.isascii():
        raise ValueError("domain")
    name = domain.strip(" \t\r\n").removesuffix(".").lower()
    if not 1 <= len(name) <= 253:
        raise ValueError("domain")
    if any(not re.fullmatch(r"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?", label)
           for label in name.split(".")):
        raise ValueError("domain")
    return name


def matches(domain, rule, mode):
    return domain == rule or (mode == "suffix" and domain.endswith("." + rule))


class Cache:
    def __init__(self, capacity):
        self.capacity = capacity
        self.entries = OrderedDict()

    def get(self, key, *, now):
        item = self.entries.get(key)
        if item is None:
            return None
        expires_at, value = item
        if expires_at <= now:
            self.entries.pop(key)
            return None
        self.entries.move_to_end(key)
        return value

    def put(self, key, value, ttl, *, now):
        if ttl <= 0 or self.capacity <= 0:
            return
        self.entries[key] = (now + ttl, value)
        self.entries.move_to_end(key)
        if len(self.entries) > self.capacity:
            self.entries.popitem(last=False)

    def count(self, *, now):
        for key, (expires_at, _) in list(self.entries.items()):
            if expires_at <= now:
                del self.entries[key]
        return len(self.entries)

    def clear(self):
        self.entries.clear()


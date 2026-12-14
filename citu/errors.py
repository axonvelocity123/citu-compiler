class CituError(Exception):
    def __init__(self, stage, message, line=None, col=None):
        super().__init__(message)
        self.stage = stage
        self.message = message
        self.line = line
        self.col = col

    def format(self, filename):
        if self.line is None:
            return f"{filename}: {self.stage} error: {self.message}"
        return f"{filename}:{self.line}:{self.col}: {self.stage} error: {self.message}"

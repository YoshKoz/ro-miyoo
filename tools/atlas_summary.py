"""ATLAS-04 report aggregation."""

ALLOWED_STATUSES = {'PASS', 'FAIL', 'WARN', 'NOT_RUN'}


def audit(rows):
    """
    Aggregate audit rows into a summary report.

    Args:
        rows: A list of dictionaries, each with 'name' (str) and 'status' (str).

    Returns:
        A dictionary with 'counts', 'overall', and 'device_status'.
        'device_status' is always 'NOT_RUN' because this tool performs
        deterministic aggregation only and does not execute device tests.

    Raises:
        ValueError: If rows is not a list of dicts, if a row is missing
                    'name' or 'status', or if a status is invalid.
    """
    if not isinstance(rows, list):
        raise ValueError("rows must be a list")

    counts = {
        'PASS': 0,
        'FAIL': 0,
        'WARN': 0,
        'NOT_RUN': 0
    }

    for row in rows:
        if not isinstance(row, dict):
            raise ValueError("each row must be a dict")

        name = row.get('name')
        if not isinstance(name, str):
            raise ValueError("each row must have a 'name' string")

        status = row.get('status')
        if status not in ALLOWED_STATUSES:
            raise ValueError(f"invalid status: {status}")

        counts[status] += 1

    if counts['FAIL'] > 0:
        overall = 'FAIL'
    elif counts['WARN'] > 0 or counts['NOT_RUN'] > 0 or len(rows) == 0:
        overall = 'INCOMPLETE'
    else:
        overall = 'PASS'

    return {
        'counts': counts,
        'overall': overall,
        'device_status': 'NOT_RUN'
    }

def source_item_findings(items, item_map):
    """
    Identifies staged item IDs that are missing from the source item database.
    
    Args:
        items (list[int]): List of staged integer item IDs.
        item_map (dict[int, dict]): Dictionary keyed by integer IDs representing 
                                    already read full source item YAMLs.
    
    Returns:
        list[dict]: A list of findings for each distinct staged ID not in item_map.
                    Each finding is {"code": "item_missing_from_source", 
                                     "detail": "item {item_id} not in source item database"}.
    """
    missing_ids = sorted(set(item_id for item_id in items if item_id not in item_map))
    return [{"code": "item_missing_from_source", "detail": f"item {item_id} not in source item database"} 
            for item_id in missing_ids]

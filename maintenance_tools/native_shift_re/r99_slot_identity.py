"""Offline interpretation of already captured WH3 records. No live process API.
The native serial is assigned on slot construction, not on every route-leg advance.
Equal serials do not prove lifetime, atomicity, route phase, or global uniqueness.
"""
CAPACITY=40
STRIDE=0x120
ENTRY_OFF=0x288
SLOT_OFF=0x18
ALIAS_OFF=0xa0
U32_MAX=0xffffffff
MOVE_VTABLE_RVA=0x0390dd00
def _uint(v,max_v,name):
    if type(v) is not int or not 0<=v<=max_v:
        raise ValueError("invalid "+name)
    return v
def alias_index(root,alias):
    _uint(root,(1<<64)-1,"root")
    _uint(alias,(1<<64)-1,"alias")
    delta=alias-root-ENTRY_OFF-SLOT_OFF-ALIAS_OFF
    if delta<0 or delta%STRIDE or delta//STRIDE>=CAPACITY:
        return None
    return delta//STRIDE
def is_active(head,count,index):
    _uint(head,CAPACITY-1,"head")
    _uint(count,CAPACITY,"count")
    _uint(index,CAPACITY-1,"index")
    return (index-head)%CAPACITY<count
def inspect(root,task_root,alias,head,count,valid_flag,slot_vtable_rva,
            creation_serial,current_serial,creation_context,current_context):
    _uint(head,CAPACITY-1,"head");_uint(count,CAPACITY,"count")
    _uint(creation_serial,U32_MAX,"creation_serial")
    _uint(current_serial,U32_MAX,"current_serial")
    index=alias_index(root,alias)
    if task_root!=root:result="ROOT_MISMATCH"
    elif index is None:result="ALIAS_NOT_INLINE_MOVE_SLOT"
    elif not is_active(head,count,index):result="ALIAS_NOT_CURRENTLY_ACTIVE"
    elif valid_flag!=1:result="ENTRY_NOT_MARKED_LIVE"
    elif slot_vtable_rva!=MOVE_VTABLE_RVA:result="NOT_VERIFIED_MOVE_TYPE"
    elif creation_context!=current_context:result="COUNTER_CONTEXT_CHANGED"
    elif creation_serial!=current_serial:result="CONSTRUCTOR_SERIAL_MISMATCH"
    else:result="STRUCTURALLY_CONSISTENT_ONLY"
    return {"status":result,"index":index,
            "is_head":index==head if index is not None and count else False,
            "lifetime_proven":False,"same_route_leg_proven":False,
            "root_cause_proven":False}

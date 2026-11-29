"""R99 public offline controls, not gameplay evidence."""
import sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"maintenance_tools"/"native_shift_re"))
from r99_slot_identity import *
ROOT=0x100000000
def sample(**changes):
    d=dict(root=ROOT,task_root=ROOT,alias=ROOT+0x340,head=39,count=2,
           valid_flag=1,slot_vtable_rva=MOVE_VTABLE_RVA,creation_serial=10,current_serial=10,
           creation_context=0x42,current_context=0x42)
    d.update(changes);return inspect(**d)
class IdentityTests(unittest.TestCase):
    def test_all_40_addresses(self):
        self.assertEqual([alias_index(ROOT,ROOT+0x340+0x120*i) for i in range(40)],list(range(40)))
    def test_outside_ring(self):
        self.assertIsNone(alias_index(ROOT,ROOT+0x340+0x120*40))
        self.assertIsNone(alias_index(ROOT,ROOT+0x33f))
    def test_misaligned(self):self.assertIsNone(alias_index(ROOT,ROOT+0x341))
    def test_wrap(self):
        self.assertTrue(is_active(39,2,0));self.assertTrue(is_active(39,2,39));self.assertFalse(is_active(39,2,1))
    def test_empty(self):self.assertFalse(is_active(0,0,0))
    def test_full(self):self.assertTrue(all(is_active(7,40,i) for i in range(40)))
    def test_bad_head(self):
        with self.assertRaises(ValueError):sample(head=40)
    def test_bad_count(self):
        with self.assertRaises(ValueError):sample(count=41)
    def test_consistency_is_not_proof(self):
        r=sample();self.assertEqual(r["status"],"STRUCTURALLY_CONSISTENT_ONLY")
        self.assertFalse(r["lifetime_proven"]);self.assertFalse(r["same_route_leg_proven"])
    def test_root_mismatch(self):self.assertEqual(sample(task_root=1)["status"],"ROOT_MISMATCH")
    def test_slot_reuse(self):self.assertEqual(sample(current_serial=11)["status"],"CONSTRUCTOR_SERIAL_MISMATCH")
    def test_counter_context_changed(self):self.assertEqual(sample(current_context=5)["status"],"COUNTER_CONTEXT_CHANGED")
    def test_reused_alias_out_of_queue(self):self.assertEqual(sample(head=1,count=1)["status"],"ALIAS_NOT_CURRENTLY_ACTIVE")
    def test_invalid_entry(self):self.assertEqual(sample(valid_flag=0)["status"],"ENTRY_NOT_MARKED_LIVE")
    def test_other_vtable(self):self.assertEqual(sample(slot_vtable_rva=0)["status"],"NOT_VERIFIED_MOVE_TYPE")
    def test_nonhead_is_not_error(self):self.assertFalse(sample()["is_head"])
    def test_counter_wrap_can_repeat(self):
        self.assertEqual((10+2**32)&0xffffffff,10)
        self.assertFalse(sample()["same_route_leg_proven"])
    def test_bad_serial(self):
        with self.assertRaises(ValueError):sample(current_serial=2**32)
if __name__=="__main__":unittest.main()

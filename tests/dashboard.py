"""Contract checks use an isolated journal and the real CLI bridge."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from dispatch import Journal

BINARY = Path(sys.argv.pop(1))


class Dashboard(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.file = Path(directory.name) / 'shift.txt'
        self.store = Journal(BINARY, self.file)
        self.state = self.store.request({'op': 'state'})

    def run_op(self, op, *args):
        return self.store.request(dict(op=op, args=list(args), revision=self.state['revision']))

    def test_seed_and_compare(self):
        report = self.state['report']
        self.assertEqual((len(self.state['vehicles']), report['free'], report['in_progress']), (12, 8, 3))
        entries = {v['id']: v for v in self.run_op('compare', 'R-01', '2', '20')['prices']}
        self.assertEqual(entries['EV-02']['quote'], dict(units=2.2032, unit='kWh', energy=1983, service=12000, total=13983,
                                                               factor=1.08, perKm=1000, rate=17, price=900, battery=60))
        self.assertEqual(entries['TRK-01']['error'], 'capacity')
        long_trip = self.run_op('compare', 'R-03', '2', '20')['prices']
        self.assertEqual(next(v['error'] for v in long_trip if v['id'] == 'EV-02'), 'battery')
        self.assertFalse(self.file.exists())

    def test_persistence_stale_revision_and_reset(self):
        initial = self.state
        result = self.run_op('plan', 'T-110', 'EV-02', 'D-02', 'R-01', '2', '20')
        self.assertEqual(result['report']['free'], 7)
        with self.assertRaisesRegex(ValueError, 'изменена'):
            self.run_op('start', 'T-110')
        self.state = Journal(BINARY, self.file).request({'op': 'state'})
        self.assertEqual(self.state, result)
        self.state = self.run_op('start', 'T-110')
        self.state = self.run_op('complete', 'T-110')
        self.assertEqual(self.state['report']['cost'], initial['report']['cost'] + 13983)
        self.assertEqual(self.state['report']['free'], 8)
        self.assertEqual(self.run_op('reset'), initial)

    def test_refusals_do_not_corrupt_history(self):
        self.state = self.run_op('plan', 'X', 'EV-02', 'D-02', 'R-01', '2', '20')
        for command in [('plan', 'Y', 'EV-02', 'D-01', 'R-01', '1', '0'),
                        ('complete', 'X'), ('remove-driver', 'D-02'),
                        ('add-driver', 'D', 'Имя\ncomplete T-109', 'C'), ('quit',), ('add-route', '<b>', 'A', 'B', '12')]:
            with self.assertRaises(ValueError):
                self.run_op(*command)
            self.assertEqual(self.run_op('state'), self.state)
        self.assertEqual(self.run_op('cancel', 'X')['report']['free'], 8)

    def test_roundtrip(self):
        label = 'ООО "Парк" \\ Юг <A>'
        self.state = self.run_op('add-route', 'R-07', label, 'Станция', '11.5')
        self.assertEqual(self.state['routes'][-1]['from'], label)
        self.state = self.run_op('add-bus', 'BUS-03', label, 'electric', '80', '900', '2200', '50', '220')
        self.assertEqual(self.state['vehicles'][2]['name'], label)
        self.state = self.run_op('add-driver', 'D-10', label, 'BD')
        self.assertEqual(self.state['drivers'][-1]['categories'], 'BD')
        self.state = self.run_op('plan', 'X', 'BUS-03', 'D-10', 'R-07', '35', '0')
        self.state = self.run_op('remove-route', 'R-07')
        self.assertEqual(self.state['trips'][-1]['route']['from'], label)


if __name__ == '__main__':
    unittest.main()

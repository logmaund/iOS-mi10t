import WitnessContract

struct Tripler: SampleOperation {
    static func transform(_ value: Int) -> Int { value * 3 }
}

// Same method shape, deliberately no declaration of conformance.
struct Unrelated {
    static func transform(_ value: Int) -> Int { fatalError("unexpected dispatch") }
}

precondition(dispatch(Tripler.self, 14) == 42)
precondition(discover(Tripler.self, -7) == -21)
precondition(discover(Unrelated.self, 14) == nil)
precondition(discover(Tripler.self, 0) == 0)
print("PASS macOS Swift resilient conformance, dynamic dispatch, unrelated type rejected, repeat lookup")

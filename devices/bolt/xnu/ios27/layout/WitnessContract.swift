// Independent host control. Keep the contract across a resilient module boundary.
public protocol SampleOperation {
    static func transform(_ value: Int) -> Int
}

@inline(never)
public func dispatch(_ operation: any SampleOperation.Type, _ value: Int) -> Int {
    operation.transform(value)
}

@inline(never)
public func discover(_ candidate: Any.Type, _ value: Int) -> Int? {
    guard let operation = candidate as? any SampleOperation.Type else { return nil }
    return dispatch(operation, value)
}

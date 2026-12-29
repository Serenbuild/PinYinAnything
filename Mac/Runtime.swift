final class Runtime {
    static var shared: Runtime?
    let engine: Engine
    let store: PersonalStore
    let languages: AppLanguages
    var english = false
    var dictionaryPanel: DictionaryPanel?
    init(_ engine: Engine, store: PersonalStore? = nil) {
        self.engine = engine
        self.store = store ?? PersonalStore(engine)
        languages = AppLanguages(beside: self.store.file)
    }
}

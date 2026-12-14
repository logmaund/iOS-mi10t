// Compile dot syntax, including a custom getter and a floating-point call.
@protocol Application
@property(nonatomic,getter=isRestoringIcon) _Bool restoringIcon;
@property(nonatomic) unsigned long long failedAutoLaunchCountForVOIP;
@end
@protocol History
@property(nonatomic) long long count;
@end
@protocol Coordinator
@property(nonatomic) double heartbeatInterval;
@end
int property_client(id<Application> app,id<History> history,id<Coordinator> coordinator) {
    if(app.restoringIcon || app.failedAutoLaunchCountForVOIP || history.count ||
       coordinator.heartbeatInterval!=0.0) return 0;
    app.restoringIcon=1;
    app.failedAutoLaunchCountForVOIP=0xfedcba9876543210ULL;
    history.count=-0x123456789LL;
    coordinator.heartbeatInterval=1.125;
    return app.restoringIcon && app.failedAutoLaunchCountForVOIP==0xfedcba9876543210ULL &&
           history.count==-0x123456789LL && coordinator.heartbeatInterval==1.125;
}

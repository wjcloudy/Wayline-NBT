// The Auto edition has one vehicle source. Pairing, permissions and the live
// pack graph all stay in the native Android screen, including before a trip.
function openDiagnostics(){
 if(typeof phone?.nbtLink==='function'){phone.nbtLink();return}
 openSheet('carFeed','BMW iDrive','<p>Open Wayline Auto on Android to connect to your i3.</p>');
}

const fs=require('fs'),path=require('path');
module.exports=file=>fs.readFileSync(file,'utf8').replace('/*__BPC_VIDEO_CONVERTER__*/',fs.readFileSync(path.join(path.dirname(file),'video_converter.js'),'utf8'));

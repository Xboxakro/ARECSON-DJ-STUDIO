package com.arecson.djstudio

import android.content.ContentValues
import android.content.Context
import android.media.*
import android.net.Uri
import android.os.Build
import android.provider.MediaStore
import java.io.*
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.*

/** Decodes tracks away from the render thread, then mixes two stereo PCM decks to AudioTrack. */
class AudioEngine(private val context: Context) {
    companion object { const val RATE = 44100; private const val BLOCK = 512 }
    data class Loaded(val title: String, val durationMs: Long, val waveform: FloatArray)
    private data class Deck(var pcm: FloatArray = FloatArray(0), var title: String = "", var pos: Long = 0L, var cue: Long = 0L, var playing: Boolean = false)
    private val lock=Any()
    private val decks=arrayOf(Deck(),Deck())
    @Volatile private var running=false
    @Volatile private var crossfade=.5f
    private var track:AudioTrack?=null
    private var worker:Thread?=null
    private var rec:RandomAccessFile?=null
    private var recFile:File?=null
    private var recBytes=0L

    fun start() {
        if(running) return
        val min=AudioTrack.getMinBufferSize(RATE,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_16BIT).coerceAtLeast(BLOCK*16)
        val t=AudioTrack.Builder().setAudioAttributes(AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build())
            .setAudioFormat(AudioFormat.Builder().setEncoding(AudioFormat.ENCODING_PCM_16BIT).setSampleRate(RATE).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).build())
            .setTransferMode(AudioTrack.MODE_STREAM).setBufferSizeInBytes(min).build()
        track=t; running=true; t.play()
        worker=Thread({ render(t) },"ARECSON-PCM").apply { priority=Thread.MAX_PRIORITY; start() }
    }

    fun load(index:Int, uri:Uri):Loaded {
        require(index in 0..1)
        val pcm=decode(uri)
        val title=context.contentResolver.query(uri,arrayOf(android.provider.OpenableColumns.DISPLAY_NAME),null,null,null)?.use { if(it.moveToFirst()) it.getString(0) else null } ?: "Pista"
        synchronized(lock) { decks[index].apply { this.pcm=pcm; this.title=title; pos=0; cue=0; playing=false } }
        val frames=pcm.size/2
        val count=min(900,max(1,frames/256))
        val wave=FloatArray(count)
        for(b in 0 until count) {
            val from=b*frames/count; val to=max(from+1,(b+1)*frames/count).coerceAtMost(frames)
            var peak=0f
            for(f in from until to) peak=max(peak,max(abs(pcm[f*2]),abs(pcm[f*2+1])))
            wave[b]=peak
        }
        return Loaded(title,frames*1000L/RATE,wave)
    }

    fun togglePlay(i:Int)=synchronized(lock) {
        val d=decks[i]; if(d.pcm.isNotEmpty()) { if(d.pos>=d.pcm.size/2L) d.pos=0; d.playing=!d.playing }
    }
    fun cue(i:Int)=synchronized(lock) {
        val d=decks[i]; if(d.pcm.isNotEmpty()) { if(d.playing) { d.pos=d.cue; d.playing=false } else d.cue=d.pos }
    }
    fun seek(i:Int,f:Float)=synchronized(lock) { val d=decks[i]; d.pos=(d.pcm.size/2*f.coerceIn(0f,1f)).toLong() }
    fun setCrossfade(v:Float) { crossfade=v.coerceIn(0f,1f) }
    fun state(i:Int):Pair<Long,Boolean> = synchronized(lock) { Pair(decks[i].pos*1000L/RATE,decks[i].playing) }

    fun startRecording():Boolean=synchronized(lock) {
        if(rec!=null) return false
        val f=File(context.cacheDir,"arecson-master-${System.currentTimeMillis()}.tmp")
        val r=RandomAccessFile(f,"rw"); r.write(ByteArray(44)); rec=r; recFile=f; recBytes=0; true
    }

    fun stopRecording():Uri? {
        val f:File
        synchronized(lock) {
            val r=rec ?: return null
            f=recFile ?: return null
            wavHeader(r,recBytes); r.close(); rec=null; recFile=null
        }
        val values=ContentValues().apply {
            put(MediaStore.Audio.Media.DISPLAY_NAME,"ARECSON_${System.currentTimeMillis()}.wav")
            put(MediaStore.Audio.Media.MIME_TYPE,"audio/wav")
            if(Build.VERSION.SDK_INT>=29) { put(MediaStore.Audio.Media.RELATIVE_PATH,"Music/ArecsonDJ"); put(MediaStore.Audio.Media.IS_PENDING,1) }
        }
        val uri=context.contentResolver.insert(MediaStore.Audio.Media.getContentUri(MediaStore.VOLUME_EXTERNAL_PRIMARY),values) ?: run { f.delete(); return null }
        try {
            context.contentResolver.openOutputStream(uri,"w")!!.use { out -> FileInputStream(f).use { it.copyTo(out) } }
            if(Build.VERSION.SDK_INT>=29) context.contentResolver.update(uri,ContentValues().apply { put(MediaStore.Audio.Media.IS_PENDING,0) },null,null)
            f.delete(); return uri
        } catch(e:Exception) { context.contentResolver.delete(uri,null,null); f.delete(); throw e }
    }

    private fun render(t:AudioTrack) {
        val shorts=ShortArray(BLOCK*2); val bytes=ByteArray(BLOCK*4)
        while(running) {
            synchronized(lock) {
                val a=decks[0]; val b=decks[1]; val ga=sqrt(1f-crossfade); val gb=sqrt(crossfade)
                for(n in 0 until BLOCK) {
                    var l=0f; var r=0f
                    if(a.playing) { if(a.pos<a.pcm.size/2L) { val p=(a.pos++).toInt()*2; l+=a.pcm[p]*ga; r+=a.pcm[p+1]*ga } else a.playing=false }
                    if(b.playing) { if(b.pos<b.pcm.size/2L) { val p=(b.pos++).toInt()*2; l+=b.pcm[p]*gb; r+=b.pcm[p+1]*gb } else b.playing=false }
                    val il=(l.coerceIn(-1f,1f)*32767).toInt(); val ir=(r.coerceIn(-1f,1f)*32767).toInt()
                    shorts[n*2]=il.toShort(); shorts[n*2+1]=ir.toShort()
                    bytes[n*4]=il.toByte(); bytes[n*4+1]=(il shr 8).toByte(); bytes[n*4+2]=ir.toByte(); bytes[n*4+3]=(ir shr 8).toByte()
                }
                rec?.let { it.write(bytes); recBytes+=bytes.size }
            }
            t.write(shorts,0,shorts.size,AudioTrack.WRITE_BLOCKING)
        }
    }

    private fun decode(uri:Uri):FloatArray {
        val ex=MediaExtractor(); ex.setDataSource(context,uri,null)
        var idx=-1; var fmt:MediaFormat?=null
        for(i in 0 until ex.trackCount) { val f=ex.getTrackFormat(i); if((f.getString(MediaFormat.KEY_MIME)?: "").startsWith("audio/")) { idx=i; fmt=f; break } }
        require(idx>=0 && fmt!=null) { "El archivo no contiene audio compatible." }
        ex.selectTrack(idx)
        val codec=MediaCodec.createDecoderByType(fmt!!.getString(MediaFormat.KEY_MIME)!!)
        codec.configure(fmt,null,null,0); codec.start()
        val out=ByteArrayOutputStream(); val info=MediaCodec.BufferInfo()
        var inputDone=false; var outputDone=false
        var rate=fmt!!.getInteger(MediaFormat.KEY_SAMPLE_RATE); var channels=fmt!!.getInteger(MediaFormat.KEY_CHANNEL_COUNT)
        var encoding=AudioFormat.ENCODING_PCM_16BIT
        try {
            while(!outputDone) {
                if(!inputDone) {
                    val ix=codec.dequeueInputBuffer(10000)
                    if(ix>=0) { val buf=codec.getInputBuffer(ix)!!; val size=ex.readSampleData(buf,0)
                        if(size<0) { codec.queueInputBuffer(ix,0,0,0,MediaCodec.BUFFER_FLAG_END_OF_STREAM); inputDone=true }
                        else { codec.queueInputBuffer(ix,0,size,ex.sampleTime,0); ex.advance() }
                    }
                }
                val ox=codec.dequeueOutputBuffer(info,10000)
                if(ox>=0) {
                    codec.getOutputBuffer(ox)?.let { buf -> if(info.size>0) { buf.position(info.offset); buf.limit(info.offset+info.size); val chunk=ByteArray(info.size); buf.get(chunk); out.write(chunk) } }
                    if(info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM!=0) outputDone=true
                    codec.releaseOutputBuffer(ox,false)
                } else if(ox==MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                    val f=codec.outputFormat; rate=f.getInteger(MediaFormat.KEY_SAMPLE_RATE); channels=f.getInteger(MediaFormat.KEY_CHANNEL_COUNT)
                    if(f.containsKey(MediaFormat.KEY_PCM_ENCODING)) encoding=f.getInteger(MediaFormat.KEY_PCM_ENCODING)
                }
            }
        } finally { runCatching { codec.stop() }; codec.release(); ex.release() }
        val raw=out.toByteArray(); val bytesPer=if(encoding==AudioFormat.ENCODING_PCM_FLOAT) 4 else 2
        val sourceFrames=raw.size/(bytesPer*channels); val src=FloatArray(sourceFrames*channels)
        val bb=ByteBuffer.wrap(raw).order(ByteOrder.LITTLE_ENDIAN)
        for(i in src.indices) src[i]=if(bytesPer==4) bb.float.coerceIn(-1f,1f) else (bb.short/32768f).coerceIn(-1f,1f)
        val target=(sourceFrames.toLong()*RATE/rate).toInt(); val stereo=FloatArray(target*2)
        for(f in 0 until target) {
            val pos=f.toDouble()*rate/RATE; val p0=pos.toInt().coerceIn(0,max(0,sourceFrames-1)); val p1=min(p0+1,max(0,sourceFrames-1)); val frac=(pos-p0).toFloat()
            for(ch in 0..1) { val c=if(channels==1) 0 else ch.coerceAtMost(channels-1); val x=src[p0*channels+c]; val y=src[p1*channels+c]; stereo[f*2+ch]=x+(y-x)*frac }
        }
        return stereo
    }

    private fun wavHeader(r:RandomAccessFile,size:Long) {
        r.seek(0); r.writeBytes("RIFF"); intLE(r,(36+size).toInt()); r.writeBytes("WAVEfmt "); intLE(r,16); shortLE(r,1); shortLE(r,2)
        intLE(r,RATE); intLE(r,RATE*4); shortLE(r,4); shortLE(r,16); r.writeBytes("data"); intLE(r,size.toInt())
    }
    private fun intLE(r:RandomAccessFile,v:Int) { r.write(v); r.write(v shr 8); r.write(v shr 16); r.write(v shr 24) }
    private fun shortLE(r:RandomAccessFile,v:Int) { r.write(v); r.write(v shr 8) }

    fun close() {
        running=false; runCatching { worker?.join(700) }; runCatching { track?.pause(); track?.flush(); track?.release() }; track=null
        synchronized(lock) { runCatching { rec?.close() }; rec=null; recFile?.delete(); recFile=null }
    }
}
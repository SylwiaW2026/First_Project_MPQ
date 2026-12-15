package com.hooligan.mpqtool

import android.net.Uri
import android.os.Bundle
import android.widget.ArrayAdapter
import android.widget.Button
import android.widget.EditText
import android.widget.ListView
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.util.Locale
import java.util.concurrent.ExecutorService
import java.util.concurrent.Executors

class MainActivity : AppCompatActivity() {
    private val worker: ExecutorService = Executors.newSingleThreadExecutor()
    private lateinit var statusText: TextView
    private lateinit var previewText: TextView
    private lateinit var filterInput: EditText
    private lateinit var fileList: ListView
    private lateinit var fileAdapter: ArrayAdapter<String>
    private var archivePath: String? = null

    private val openArchive = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) {
            loadArchive(uri)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        statusText = findViewById(R.id.status_text)
        previewText = findViewById(R.id.preview_text)
        filterInput = findViewById(R.id.filter_input)
        fileList = findViewById(R.id.file_list)
        fileAdapter = ArrayAdapter(this, android.R.layout.simple_list_item_1, mutableListOf())
        fileList.adapter = fileAdapter

        findViewById<Button>(R.id.open_archive_button).setOnClickListener {
            openArchive.launch(arrayOf("*/*"))
        }
        filterInput.addTextChangedListener(object : android.text.TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, start: Int, count: Int, after: Int) = Unit
            override fun onTextChanged(s: CharSequence?, start: Int, before: Int, count: Int) {
                fileAdapter.filter.filter(s)
            }
            override fun afterTextChanged(s: android.text.Editable?) = Unit
        })
        fileList.setOnItemClickListener { _, _, position, _ ->
            val name = fileAdapter.getItem(position) ?: return@setOnItemClickListener
            showFile(name.replace('/', '\\'))
        }
    }

    private fun loadArchive(uri: Uri) {
        statusText.text = getString(R.string.copying_archive)
        previewText.text = ""
        fileAdapter.clear()
        archivePath = null

        worker.execute {
            val cachedArchive = File(cacheDir, "selected-archive.mpq")
            try {
                val input = contentResolver.openInputStream(uri)
                    ?: throw IOException("The selected document could not be opened")
                input.use { source ->
                    FileOutputStream(cachedArchive).use { destination ->
                        source.copyTo(destination)
                    }
                }

                val files = listMpqFiles(cachedArchive.absolutePath)
                runOnUiThread {
                    archivePath = cachedArchive.absolutePath
                    fileAdapter.addAll(files.map { it.replace('\\', '/') })
                    statusText.text = getString(R.string.archive_opened, files.size)
                }
            } catch (error: IOException) {
                cachedArchive.delete()
                showError(getString(R.string.archive_open_failed, error.message ?: error.javaClass.simpleName))
            } catch (error: IllegalStateException) {
                cachedArchive.delete()
                showError(getString(R.string.archive_open_failed, error.message ?: error.javaClass.simpleName))
            }
        }
    }

    private fun showFile(fileName: String) {
        val currentArchive = archivePath ?: return
        statusText.text = getString(R.string.reading_file)
        worker.execute {
            try {
                val size = getMpqFileSize(currentArchive, fileName)
                val preview = if (isTextFile(fileName)) {
                    try {
                        String(readMpqFile(currentArchive, fileName, MAX_PREVIEW_BYTES), Charsets.UTF_8)
                    } catch (error: IllegalArgumentException) {
                        getString(R.string.preview_too_large)
                    }
                } else {
                    getString(R.string.binary_file)
                }

                runOnUiThread {
                    statusText.text = getString(R.string.file_metadata, fileName, size)
                    previewText.text = preview
                }
            } catch (error: IllegalArgumentException) {
                showError(error.message ?: getString(R.string.file_read_failed))
            } catch (error: IllegalStateException) {
                showError(error.message ?: getString(R.string.file_read_failed))
            }
        }
    }

    private fun showError(message: String) {
        runOnUiThread {
            statusText.text = message
        }
    }

    private fun isTextFile(fileName: String): Boolean {
        val extension = fileName.substringAfterLast('.', "").lowercase(Locale.ROOT)
        return extension in setOf("txt", "h", "hpp", "c", "cpp", "json", "ini", "xml", "cfg")
    }

    override fun onDestroy() {
        worker.shutdownNow()
        super.onDestroy()
    }

    private external fun listMpqFiles(archivePath: String): Array<String>
    private external fun getMpqFileSize(archivePath: String, fileName: String): Long
    private external fun readMpqFile(archivePath: String, fileName: String, maxBytes: Int): ByteArray

    companion object {
        private const val MAX_PREVIEW_BYTES = 256 * 1024

        init {
            System.loadLibrary("mpqtool")
        }
    }
}
